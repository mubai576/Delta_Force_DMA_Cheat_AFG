// 坐标捕获模块实现。
// 该特性默认关闭，仅在 AFG_POSITION_CAPTURE=1 时由后台线程维护 ATK 探针捕获，
// 并持续解析解密分发器事件，成功样本按组件地址
// 写入带序号和新鲜度的缓存；读侧只消费仍属于当前 PID/世界且未过期的坐标，
// 任意失败都返回 false，由上层回退到本地阴影解密链路。
#include "PositionCapture.h"

#include "PositionCaptureFormat.h"
#include "Positions.h"
#include "../Game/Offsets.h"
#include "../Platform/Atk/AtkEventBus.h"
#include "../Memory/AtkThreadXState.h"
#include "../Memory/Backend.h"
#include "../Memory/Mem.h"
#include "../Update/Update.h"
#include "../Function/Logger.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace position_capture {
namespace {

constexpr std::uint64_t kPointerMask40 = 0xFFFFFFFFFFULL;
constexpr std::uint32_t kStatusNotFound = 0xC0000225u;
constexpr std::uint32_t kStatusNotSupported = 0xC00000BBu;
constexpr std::uint32_t kStatusDeviceNotReady = 0xC00000A3u;
constexpr std::uint8_t kDispatcherSignature[11] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x44, 0x0F, 0xB6, 0x4A, 0x03};

// Final exit points of the 0x3187F60 encrypted-vector dispatcher.
// Internal call return sites (e.g. 0x317E57F/0x317E6CE/0x317DBB0) are not
// final exits and are intentionally excluded.
constexpr std::uint64_t kExitRvas[] = {
    0x317B9ADULL, 0x317BBDEULL, 0x317C3A5ULL,
    0x317C120ULL, 0x317C9B6ULL, 0x317E8A1ULL,
};
constexpr std::uint32_t kExitCount =
    static_cast<std::uint32_t>(sizeof(kExitRvas) / sizeof(kExitRvas[0]));

struct Config {
  bool enabled = false;
  int poll_ms = 4;
  int ttl_ms = 120;
  int log_ms = 5000;
  int roster_ms = 1000;
  int drain_max_polls = 16;
};

int EnvInt(const char* name, int fallback) {
  const char* value = std::getenv(name);
  if (!value || !value[0]) return fallback;
  char* end = nullptr;
  const long parsed = std::strtol(value, &end, 10);
  if (end == value || parsed <= 0 || parsed > 600000) return fallback;
  return static_cast<int>(parsed);
}

const Config& GetConfig() {
  static const Config cfg = []() {
    Config c;
    c.enabled = CaptureEnabledFromEnvValue(
        std::getenv("AFG_POSITION_CAPTURE"));
    c.poll_ms = EnvInt("AFG_POSITION_CAPTURE_POLL_MS", c.poll_ms);
    c.ttl_ms = EnvInt("AFG_POSITION_CAPTURE_TTL_MS", c.ttl_ms);
    c.log_ms = EnvInt("AFG_POSITION_CAPTURE_LOG_MS", c.log_ms);
    c.roster_ms = EnvInt("AFG_POSITION_CAPTURE_ROSTER_MS", c.roster_ms);
    c.drain_max_polls =
        EnvInt("AFG_POSITION_CAPTURE_DRAIN_POLLS", c.drain_max_polls);
    return c;
  }();
  return cfg;
}

bool DebugEnabled() {
  static const bool enabled = []() {
    const char* v = std::getenv("AFG_POSITION_CAPTURE_DEBUG");
    return v && v[0] && std::strcmp(v, "0") != 0;
  }();
  return enabled;
}

std::uint64_t MonotonicMs() {
  return static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::milliseconds>(
          std::chrono::steady_clock::now().time_since_epoch())
          .count());
}

bool Ptr40Ok(std::uint64_t value) {
  return value >= 0x10000ULL && value <= 0x7FFFFFFFFFFFULL &&
         (value & 7ULL) == 0ULL;
}

// Resolves plaintext or 40-bit XOR-protected (high 16 bits tagged) pointers.
std::uint64_t ResolvePtr40(std::uint64_t raw) {
  const std::uint64_t low = raw & kPointerMask40;
  if (!low) return 0;
  if (Ptr40Ok(low)) return low;
  const std::uint64_t key = GamePositions::ProtectedPointerKey();
  if (!key) return 0;
  const std::uint64_t decoded = (low ^ key) & kPointerMask40;
  if (decoded != low && Ptr40Ok(decoded)) return decoded;
  return 0;
}

struct PositionEntry {
  FVector pos{};
  std::uint64_t seq = 0;
  std::uint64_t tsc = 0;
  std::uint64_t received_ms = 0;
  std::uint32_t pid = 0;
  bool player_linked = false;
};

// 捕获线程发布数据，坐标读取器只读取结果而不触发游戏内存访问。
// 所有映射和位置缓存统一由 g_state_mutex 保护，读侧不会拿到半更新状态。
struct PlayerInfo {
  std::uint64_t player_state = 0;
  std::uint64_t pawn = 0;
  std::uint64_t root = 0;
  std::uint64_t mesh = 0;
};

struct CacheState {
  std::unordered_map<std::uint64_t, PositionEntry> positions;
  std::unordered_map<std::uint64_t, PlayerInfo> players;  // key: pawn
  std::unordered_map<std::uint64_t, std::uint64_t> component_to_pawn;
  std::unordered_set<std::uint64_t> unknown_components;
};

std::mutex g_state_mutex;
CacheState g_state;

std::mutex g_thread_mutex;
std::thread g_thread;
std::atomic<bool> g_thread_started{false};
std::atomic<bool> g_stop{false};
std::condition_variable g_cv;
std::mutex g_cv_mutex;

std::atomic<std::uint32_t> g_desired_pid{0};
std::atomic<std::uint64_t> g_desired_base{0};
std::atomic<std::uint64_t> g_desired_world{0};
std::atomic<bool> g_reset_pending{false};
std::atomic<bool> g_acquisition_allowed{false};
std::atomic<std::uint64_t> g_wait_generation{0};

// 诊断与测试读取的累计计数；热路径使用原子累加，避免为统计额外争用缓存锁。
std::atomic<std::uint64_t> g_requests{0};
std::atomic<std::uint64_t> g_hits{0};
std::atomic<std::uint64_t> g_misses{0};
std::atomic<std::uint64_t> g_stale{0};
std::atomic<std::uint64_t> g_fallbacks{0};
std::atomic<std::uint64_t> g_polls{0};
std::atomic<std::uint64_t> g_poll_errors{0};
std::atomic<std::uint64_t> g_poll_time_ns{0};
std::atomic<std::uint64_t> g_poll_max_ns{0};
std::atomic<std::uint64_t> g_events{0};
std::atomic<std::uint64_t> g_events_player{0};
std::atomic<std::uint64_t> g_events_other{0};
std::atomic<std::uint64_t> g_events_rejected{0};
std::atomic<std::uint64_t> g_reject_capture_id{0};
std::atomic<std::uint64_t> g_reject_pid{0};
std::atomic<std::uint64_t> g_reject_target{0};
std::atomic<std::uint64_t> g_reject_unpaired{0};
std::atomic<std::uint64_t> g_reject_no_entry{0};
std::atomic<std::uint64_t> g_reject_no_xmm{0};
std::atomic<std::uint64_t> g_reject_decode{0};
std::atomic<std::uint64_t> g_reject_parse{0};
std::atomic<std::uint64_t> g_reject_rdx{0};
std::atomic<std::uint64_t> g_reject_component{0};
std::atomic<std::uint64_t> g_reject_pos_bad{0};
std::atomic<std::uint64_t> g_reject_pos_zero{0};
std::atomic<std::uint32_t> g_reject_sample_logs[8]{};
std::atomic<std::uint64_t> g_events_by[4]{};
std::atomic<std::uint64_t> g_requests_by[4]{};
std::atomic<std::uint64_t> g_hits_by[4]{};
std::atomic<std::uint64_t> g_misses_by[4]{};
std::atomic<std::uint64_t> g_stale_by[4]{};
std::atomic<std::uint64_t> g_hit_age_sum_ms{0};
std::atomic<std::uint64_t> g_hit_age_max_ms{0};
std::atomic<std::uint64_t> g_hit_age_buckets[4]{};
std::atomic<std::uint64_t> g_roster_reads{0};
std::atomic<std::uint64_t> g_owner_reads{0};
std::atomic<std::uint64_t> g_roster_ns{0};
std::atomic<std::uint64_t> g_process_ns{0};
std::atomic<std::uint64_t> g_dropped_events{0};
std::atomic<std::uint64_t> g_last_seq{0};

std::atomic<bool> g_installed{false};
std::atomic<std::uint64_t> g_capture_id{0};
std::atomic<std::uint64_t> g_target_address{0};
std::atomic<std::uint32_t> g_installed_pid{0};
std::atomic<std::uint32_t> g_exit_count{0};

void WaitForNext(std::uint64_t ms) {
  std::unique_lock<std::mutex> lock(g_cv_mutex);
  const std::uint64_t generation =
      g_wait_generation.load(std::memory_order_acquire);
  g_cv.wait_for(lock, std::chrono::milliseconds(ms),
                [generation]() {
                  return g_stop.load(std::memory_order_acquire) ||
                         g_wait_generation.load(std::memory_order_acquire) !=
                             generation;
                });
}

void OnEventBusCapture(void*) {
  // EventHub 的 CAPTURE 记录只携带元数据，完整捕获记录仍在驱动环中。
  // 这里只负责立即唤醒轮询线程，由 PollOnce 按 EventSeq 拉取完整负载。
  g_wait_generation.fetch_add(1u, std::memory_order_acq_rel);
  g_cv.notify_all();
}

void ClearCacheLocked() {
  g_state.positions.clear();
  g_state.players.clear();
  g_state.component_to_pawn.clear();
  g_state.unknown_components.clear();
}

void ClearRuntimeCache() {
  std::lock_guard<std::mutex> lock(g_state_mutex);
  ClearCacheLocked();
}

bool DispatcherSignatureMatches(std::uint64_t target) {
  std::array<std::uint8_t, sizeof(kDispatcherSignature)> bytes{};
  if (!mem::Read(target, bytes.data(), bytes.size())) return false;
  return std::memcmp(bytes.data(), kDispatcherSignature,
                     sizeof(kDispatcherSignature)) == 0;
}

void LogStatus(const char* action, std::uint64_t target,
               const atk_xstate::CaptureStatus& status) {
  LOG_ERROR("位置捕获",
            "%s失败：目标=0x%llX 传输错误=%u 协议状态=%u 内核状态=0x%08lX Win32 错误=%ld。",
            action, static_cast<unsigned long long>(target),
            status.transport_error, status.wire_status,
            static_cast<unsigned long>(static_cast<std::uint32_t>(
                status.kernel_ntstatus)),
            static_cast<long>(status.win32_error));
}

bool InstallCapture(std::uint32_t pid, std::uint64_t base,
                    std::uint64_t* out_capture_id) {
  if (!out_capture_id || pid == 0u || base == 0u) return false;
  *out_capture_id = 0u;
  const std::uint64_t target = base + position_current::DispatcherRva;
  if (!DispatcherSignatureMatches(target)) {
    LOG_WARN("位置捕获", "分发器签名不匹配：PID=%u 目标=0x%llX。",
             pid, static_cast<unsigned long long>(target));
    return false;
  }

  atk_xstate::WireCaptureInstallParams params{};
  params.struct_size = sizeof(params);
  params.mode = atk_xstate::kCapModeProbePair;
  params.scope = atk_xstate::kCapScopeUser;
  params.target_pid = pid;
  params.process_create_time = 0u;  // driver binds current process generation
  params.target_address = target;
  params.exit_count = kExitCount;
  params.slot_count = 0u;
  for (std::uint32_t i = 0u; i < kExitCount; ++i) {
    params.exit_addresses[i] = base + kExitRvas[i];
  }

  std::uint64_t capture_id = 0u;
  atk_xstate::CaptureStatus status{};
  const bool ok =
      atk_xstate::CaptureInstall(params, &capture_id, &status);
  if (!ok || capture_id == 0u) {
    if (!ok) {
      LogStatus("安装捕获探针", target, status);
    } else {
      LOG_ERROR("位置捕获", "安装捕获探针后未返回捕获 ID：目标=0x%llX。",
                static_cast<unsigned long long>(target));
    }
    return false;
  }
  *out_capture_id = capture_id;
  LOG_INFO("位置捕获",
           "捕获探针已安装：PID=%u 目标=0x%llX 捕获 ID=%llu 出口=%u "
           "轮询间隔=%dms 有效期=%dms 名册刷新=%dms。",
           pid, static_cast<unsigned long long>(target),
           static_cast<unsigned long long>(capture_id), kExitCount,
           GetConfig().poll_ms, GetConfig().ttl_ms,
           GetConfig().roster_ms);
  return true;
}

bool RemoveCapture(std::uint32_t pid, std::uint64_t capture_id,
                   bool log_success) {
  if (capture_id == 0u) return true;
  atk_xstate::CaptureStatus status{};
  bool ok = atk_xstate::CaptureRemove(capture_id, &status);
  if (!ok) {
    // One explicit retry beyond the wrapper's transport retry.
    ok = atk_xstate::CaptureRemove(capture_id, &status);
  }
  if (ok) {
    if (log_success) {
      LOG_INFO("位置捕获", "捕获探针已移除：PID=%u 捕获 ID=%llu。", pid,
               static_cast<unsigned long long>(capture_id));
    }
    return true;
  } else {
    LOG_WARN("位置捕获",
             "移除捕获探针失败：PID=%u 捕获 ID=%llu 传输错误=%u 协议状态=%u "
             "内核状态=0x%08lX Win32 错误=%ld。",
             pid, static_cast<unsigned long long>(capture_id),
             status.transport_error, status.wire_status,
             static_cast<unsigned long>(static_cast<std::uint32_t>(
                 status.kernel_ntstatus)),
             static_cast<long>(status.win32_error));
  }
  return false;
}

bool ReadCounted(std::uint64_t address, void* buffer, std::size_t bytes,
                 std::atomic<std::uint64_t>& read_counter) {
  read_counter.fetch_add(1u, std::memory_order_relaxed);
  return mem::Read(address, buffer, bytes);
}

void RefreshPlayerRoster(std::uint32_t pid, std::uint64_t world) {
  const auto started = std::chrono::steady_clock::now();
  struct Timer {
    std::chrono::steady_clock::time_point started;
    ~Timer() {
      g_roster_ns.fetch_add(
          static_cast<std::uint64_t>(
              std::chrono::duration_cast<std::chrono::nanoseconds>(
                  std::chrono::steady_clock::now() - started)
                  .count()),
          std::memory_order_relaxed);
    }
  } timer{started};
  std::uint64_t game_state = 0u;
  std::uint64_t game_world = 0u;
  {
    std::shared_lock<std::shared_mutex> lock(GameLock);
    game_state = GData::Game.ADFMGameState;
    game_world = GData::Game.Uworld;
  }
  if (!Ptr40Ok(game_state) || (game_world != 0u && world != 0u &&
                               game_world != world)) {
    return;
  }
  std::uint64_t array_raw = 0u;
  std::uint32_t count = 0u;
  if (!ReadCounted(game_state + position_current::GameStatePlayerArrayOffset,
                   &array_raw, sizeof(array_raw), g_roster_reads) ||
      !ReadCounted(game_state + position_current::GameStatePlayerArrayOffset + 8u,
                   &count, sizeof(count), g_roster_reads)) {
    return;
  }
  if (count > 4096u) return;

  std::unordered_map<std::uint64_t, PlayerInfo> players;
  if (count > 0u) {
    const std::uint64_t array = ResolvePtr40(array_raw);
    if (!Ptr40Ok(array)) return;
    const std::uint32_t scan = (std::min)(count, 512u);
    for (std::uint32_t i = 0u; i < scan; ++i) {
      if (!g_acquisition_allowed.load(std::memory_order_acquire)) return;
      std::uint64_t ps_raw = 0u;
      if (!ReadCounted(array + static_cast<std::uint64_t>(i) * 8ULL, &ps_raw,
                       sizeof(ps_raw), g_roster_reads)) {
        continue;
      }
      const std::uint64_t ps = ResolvePtr40(ps_raw);
      if (!Ptr40Ok(ps)) continue;
      std::uint64_t pawn_raw = 0u;
      if (!ReadCounted(ps + position_current::PlayerStatePawnOffset, &pawn_raw,
                       sizeof(pawn_raw), g_roster_reads)) {
        continue;
      }
      const std::uint64_t pawn = ResolvePtr40(pawn_raw);
      if (!Ptr40Ok(pawn)) continue;
      std::uint64_t back = 0u;
      if (!ReadCounted(pawn + 0x390ULL, &back, sizeof(back), g_roster_reads) ||
          (back & kPointerMask40) != (ps & kPointerMask40)) {
        continue;
      }

      std::uint64_t root = 0u;
      {
        std::uint64_t root_raw = 0u;
        if (ReadCounted(pawn + 0x180ULL, &root_raw, sizeof(root_raw),
                        g_roster_reads)) {
          root = GamePositions::ResolveRootComponent(pawn, root_raw);
        }
      }
      std::uint64_t mesh = 0u;
      if (Off.USkeletalMeshComponent != 0u) {
        std::uint64_t mesh_raw = 0u;
        if (ReadCounted(pawn + Off.USkeletalMeshComponent, &mesh_raw,
                        sizeof(mesh_raw), g_roster_reads)) {
          mesh = GamePositions::ResolveProtectedPointer(
              mesh_raw, [pawn](std::uint64_t component) {
                using GamePositions::PointerCheck;
                if (!Ptr40Ok(component)) return PointerCheck::Invalid;
                std::uint64_t outer = 0u;
                if (!ReadCounted(component + 0x10ULL, &outer,
                                 sizeof(outer), g_roster_reads)) {
                  return PointerCheck::ReadFailed;
                }
                return (outer & kPointerMask40) == (pawn & kPointerMask40)
                           ? PointerCheck::Valid
                           : PointerCheck::Invalid;
              });
        }
      }
      if (root == 0u && mesh == 0u) continue;
      players[pawn] = PlayerInfo{ps, pawn, root, mesh};
    }
  }

  std::lock_guard<std::mutex> lock(g_state_mutex);
  if (!g_acquisition_allowed.load(std::memory_order_acquire) ||
      g_reset_pending.load(std::memory_order_acquire) ||
      g_desired_pid.load(std::memory_order_relaxed) != pid ||
      g_desired_world.load(std::memory_order_acquire) != world) {
    return;
  }
  std::unordered_map<std::uint64_t, std::uint64_t> components;
  components.reserve(players.size() * 2u + g_state.component_to_pawn.size());
  for (const auto& entry : players) {
    const PlayerInfo& info = entry.second;
    if (info.root) components[info.root] = entry.first;
    if (info.mesh) components[info.mesh] = entry.first;
  }
  // Keep lazily discovered components while their owning pawn is still in the
  // PlayerArray.
  for (const auto& entry : g_state.component_to_pawn) {
    if (players.find(entry.second) == players.end()) continue;
    if (components.find(entry.first) == components.end()) {
      components[entry.first] = entry.second;
    }
  }
  g_state.players.swap(players);
  g_state.component_to_pawn.swap(components);
  for (auto it = g_state.unknown_components.begin();
       it != g_state.unknown_components.end();) {
    if (g_state.component_to_pawn.find(*it) !=
        g_state.component_to_pawn.end()) {
      it = g_state.unknown_components.erase(it);
    } else {
      ++it;
    }
  }
}

// 缓存保留时间明显长于读侧 TTL，便于诊断短暂停顿；超过容量上限时整体清空，
// 防止异常地址持续涌入导致内存无界增长。
void PrunePositions(std::uint64_t now_ms) {
  const std::uint64_t max_age_ms =
      (std::max)(static_cast<std::uint64_t>(GetConfig().ttl_ms) * 8ULL,
                 5000ULL);
  std::lock_guard<std::mutex> lock(g_state_mutex);
  for (auto it = g_state.positions.begin(); it != g_state.positions.end();) {
    if (now_ms > it->second.received_ms &&
        now_ms - it->second.received_ms > max_age_ms) {
      it = g_state.positions.erase(it);
    } else {
      ++it;
    }
  }
  if (g_state.positions.size() > 20000u) {
    g_state.positions.clear();
  }
}

struct RawPoll {
  bool ok = false;
  atk_xstate::WireCapturePollInfo info{};
  atk_xstate::CaptureStatus status{};
};

RawPoll PollOnce(std::uint64_t capture_id, std::uint32_t pid,
                 std::uint64_t after_seq, std::vector<std::uint8_t>& buffer) {
  RawPoll result{};
  atk_xstate::WireCapturePollParams params{};
  params.struct_size = sizeof(params);
  params.after_seq = after_seq;
  params.capture_id_filter = capture_id;
  params.process_id_filter = pid;
  params.max_events = atk_xstate::kCapMaxEventsPerPoll;
  params.flags = 0u;
  params.max_payload_bytes =
      static_cast<std::uint32_t>(buffer.size());

  result.info.struct_size = sizeof(result.info);
  const auto start = std::chrono::steady_clock::now();
  result.ok = atk_xstate::CapturePoll(params, buffer.data(),
                                      static_cast<std::uint32_t>(buffer.size()),
                                      &result.info, &result.status);
  const auto elapsed_ns =
      static_cast<std::uint64_t>(
          std::chrono::duration_cast<std::chrono::nanoseconds>(
              std::chrono::steady_clock::now() - start)
              .count());
  g_polls.fetch_add(1u, std::memory_order_relaxed);
  g_poll_time_ns.fetch_add(elapsed_ns, std::memory_order_relaxed);
  std::uint64_t prev_max =
      g_poll_max_ns.load(std::memory_order_relaxed);
  while (elapsed_ns > prev_max &&
         !g_poll_max_ns.compare_exchange_weak(prev_max, elapsed_ns,
                                              std::memory_order_relaxed)) {
  }
  if (!result.ok) {
    g_poll_errors.fetch_add(1u, std::memory_order_relaxed);
  }
  return result;
}

// 逐层校验事件归属、配对标志和寄存器完整性，再执行解密并生成局部样本。
// 只有整批解析和校验结束后才在 g_state_mutex 下发布位置，避免向读侧暴露
// 其它进程、其它捕获组或上一世界残留的数据。
void ProcessPollPayload(const std::uint8_t* payload,
                        std::uint32_t payload_bytes,
                        std::uint32_t event_count, std::uint64_t capture_id,
                        std::uint32_t pid, std::uint64_t world,
                        std::uint64_t target) {
  struct Sample {
    std::uint64_t component = 0;
    std::uint64_t seq = 0;
    std::uint64_t tsc = 0;
    FVector pos{};
  };
  std::vector<Sample> samples;
  samples.reserve(event_count);
  std::size_t cursor = 0u;
  std::uint64_t rejected = 0u;
  std::uint64_t reject_capture = 0u, reject_pid = 0u, reject_target = 0u;
  std::uint64_t reject_unpaired = 0u, reject_no_entry = 0u,
                reject_no_xmm = 0u, reject_decode = 0u, reject_parse = 0u;
  std::uint64_t reject_rdx = 0u, reject_component = 0u, reject_pos_bad = 0u,
                reject_pos_zero = 0u;
  for (std::uint32_t i = 0u; i < event_count; ++i) {
    atk_xstate::WireCaptureEvent evt{};
    if (!atk_xstate::ParseCaptureEventRecord(payload, payload_bytes, &cursor,
                                              &evt)) {
      ++rejected;
      ++reject_parse;
      break;
    }
    if (evt.capture_id != capture_id) {
      ++rejected;
      ++reject_capture;
      continue;
    }
    if (evt.process_id != pid) {
      ++rejected;
      ++reject_pid;
      continue;
    }
    if (evt.target_address != target) {
      ++rejected;
      ++reject_target;
      continue;
    }
    if ((evt.flags & atk_xstate::kCapEvtFlagPaired) == 0u) {
      ++rejected;
      ++reject_unpaired;
      continue;
    }
    if ((evt.flags & atk_xstate::kCapEvtFlagHasEntryRegs) == 0u) {
      ++rejected;
      ++reject_no_entry;
      continue;
    }
    if ((evt.flags & atk_xstate::kCapEvtFlagHasExitXmm0) == 0u) {
      ++rejected;
      ++reject_no_xmm;
      continue;
    }
    DispatcherSample decoded{};
    DecodeFailure decode_failure = DecodeFailure::None;
    if (!DecodeDispatcherPairEx(evt, target, capture_id, pid, &decoded,
                                &decode_failure)) {
      ++rejected;
      ++reject_decode;
      switch (decode_failure) {
      case DecodeFailure::Rdx: ++reject_rdx; break;
      case DecodeFailure::Component: ++reject_component; break;
      case DecodeFailure::PositionBad: ++reject_pos_bad; break;
      case DecodeFailure::PositionZero: ++reject_pos_zero; break;
      default: break;
      }
      const std::size_t reason_index = static_cast<std::size_t>(decode_failure);
      if (reason_index < 8u &&
          g_reject_sample_logs[reason_index].fetch_add(
              1u, std::memory_order_relaxed) < 2u) {
        const std::uint64_t rdx =
            evt.entry_gpr[atk_xstate::kCapRegRdx - 1u];
        float rx = 0.f, ry = 0.f, rz = 0.f;
        std::memcpy(&rx, evt.exit_xmm0 + 0, sizeof(rx));
        std::memcpy(&ry, evt.exit_xmm0 + 4, sizeof(ry));
        std::memcpy(&rz, evt.exit_xmm0 + 8, sizeof(rz));
        LOG_DEBUG("位置捕获",
                  "拒绝样本：原因=%u 序号=%llu 标志=0x%X RDX=0x%llX "
                  "组件=0x%llX 坐标=(%.3f,%.3f,%.3f) RAX=0x%llX "
                  "出口 RDX=0x%llX 返回地址=0x%llX 线程 ID=%u。",
                  static_cast<unsigned>(decode_failure),
                  static_cast<unsigned long long>(evt.event_seq),
                  evt.flags, static_cast<unsigned long long>(rdx),
                  static_cast<unsigned long long>(
                      rdx > kComponentHandlerOffset
                          ? rdx - kComponentHandlerOffset
                          : 0ULL),
                  rx, ry, rz,
                  static_cast<unsigned long long>(evt.exit_rax),
                  static_cast<unsigned long long>(evt.exit_rdx),
                  static_cast<unsigned long long>(evt.return_address),
                  evt.thread_id);
      }
      continue;
    }
    Sample sample;
    sample.component = decoded.component;
    sample.seq = evt.event_seq;
    sample.tsc = evt.timestamp_tsc;
    sample.pos = FVector(decoded.x, decoded.y, decoded.z);
    samples.push_back(sample);
  }
  if (rejected) {
    g_events_rejected.fetch_add(rejected, std::memory_order_relaxed);
  }
  if (reject_capture) g_reject_capture_id.fetch_add(reject_capture, std::memory_order_relaxed);
  if (reject_pid) g_reject_pid.fetch_add(reject_pid, std::memory_order_relaxed);
  if (reject_target) g_reject_target.fetch_add(reject_target, std::memory_order_relaxed);
  if (reject_unpaired) g_reject_unpaired.fetch_add(reject_unpaired, std::memory_order_relaxed);
  if (reject_no_entry) g_reject_no_entry.fetch_add(reject_no_entry, std::memory_order_relaxed);
  if (reject_no_xmm) g_reject_no_xmm.fetch_add(reject_no_xmm, std::memory_order_relaxed);
  if (reject_decode) g_reject_decode.fetch_add(reject_decode, std::memory_order_relaxed);
  if (reject_parse) g_reject_parse.fetch_add(reject_parse, std::memory_order_relaxed);
  if (reject_rdx) g_reject_rdx.fetch_add(reject_rdx, std::memory_order_relaxed);
  if (reject_component) g_reject_component.fetch_add(reject_component, std::memory_order_relaxed);
  if (reject_pos_bad) g_reject_pos_bad.fetch_add(reject_pos_bad, std::memory_order_relaxed);
  if (reject_pos_zero) g_reject_pos_zero.fetch_add(reject_pos_zero, std::memory_order_relaxed);
  if (samples.empty()) return;
  g_events.fetch_add(samples.size(), std::memory_order_relaxed);

  // Find components not yet associated with a PlayerArray pawn. Only the
  // first few unseen components per poll are owner-probed so a burst of
  // non-player components cannot turn into an IO storm.
  std::vector<std::uint64_t> unknown_candidates;
  {
    std::lock_guard<std::mutex> lock(g_state_mutex);
    for (const auto& sample : samples) {
      if (g_state.component_to_pawn.find(sample.component) !=
          g_state.component_to_pawn.end()) {
        continue;
      }
      if (g_state.unknown_components.find(sample.component) !=
          g_state.unknown_components.end()) {
        continue;
      }
      if (std::find(unknown_candidates.begin(), unknown_candidates.end(),
                    sample.component) == unknown_candidates.end()) {
        unknown_candidates.push_back(sample.component);
      }
    }
  }
  constexpr std::size_t kMaxOwnerProbesPerPoll = 32u;
  if (unknown_candidates.size() > kMaxOwnerProbesPerPoll) {
    unknown_candidates.resize(kMaxOwnerProbesPerPoll);
  }
  struct OwnerProbe {
    std::uint64_t component = 0;
    std::uint64_t owner = 0;
    bool read_ok = false;
  };
  std::vector<OwnerProbe> probes;
  probes.reserve(unknown_candidates.size());
  for (std::uint64_t component : unknown_candidates) {
    OwnerProbe probe;
    probe.component = component;
    std::uint64_t outer = 0u;
    probe.read_ok =
        ReadCounted(component + 0x10ULL, &outer, sizeof(outer), g_owner_reads);
    if (probe.read_ok) probe.owner = outer & kPointerMask40;
    probes.push_back(probe);
  }

  const std::uint64_t now_ms = MonotonicMs();
  std::uint64_t player_events = 0u;
  std::uint64_t other_events = 0u;
  std::array<std::uint64_t, 4> category_events{};
  {
    std::lock_guard<std::mutex> lock(g_state_mutex);
    if (!g_acquisition_allowed.load(std::memory_order_acquire) ||
        g_reset_pending.load(std::memory_order_acquire) ||
        g_capture_id.load(std::memory_order_relaxed) != capture_id ||
        g_desired_pid.load(std::memory_order_relaxed) != pid ||
        g_desired_world.load(std::memory_order_acquire) != world) {
      return;
    }
    for (const auto& probe : probes) {
      if (probe.read_ok && probe.owner != 0u &&
          g_state.players.find(probe.owner) != g_state.players.end()) {
        g_state.component_to_pawn[probe.component] = probe.owner;
      } else if (probe.read_ok) {
        g_state.unknown_components.insert(probe.component);
      }
    }
    for (const auto& sample : samples) {
      bool linked = false;
      int category = 3;
      const auto link = g_state.component_to_pawn.find(sample.component);
      if (link != g_state.component_to_pawn.end()) {
        const auto player = g_state.players.find(link->second);
        if (player != g_state.players.end()) {
          linked = true;
          if (player->second.root == sample.component) {
            category = 0;
          } else if (player->second.mesh == sample.component) {
            category = 1;
          } else {
            category = 2;
          }
        }
      }
      if (linked) {
        ++player_events;
      } else {
        ++other_events;
      }
      ++category_events[category];
      if (DebugEnabled() && category == 0) {
        static std::atomic<std::uint32_t> dbg{0};
        if (dbg.fetch_add(1u, std::memory_order_relaxed) < 6u) {
          const auto link = g_state.component_to_pawn.find(sample.component);
          const auto player =
              link != g_state.component_to_pawn.end()
                  ? g_state.players.find(link->second)
                  : g_state.players.end();
          LOG_DEBUG("位置捕获",
                    "玩家事件：组件=0x%llX 所属 Pawn=0x%llX 根组件=0x%llX "
                    "网格组件=0x%llX 坐标=(%.1f,%.1f,%.1f) 序号=%llu。",
                    static_cast<unsigned long long>(sample.component),
                    static_cast<unsigned long long>(link->second),
                    static_cast<unsigned long long>(
                        player != g_state.players.end()
                            ? player->second.root
                            : 0ULL),
                    static_cast<unsigned long long>(
                        player != g_state.players.end()
                            ? player->second.mesh
                            : 0ULL),
                    sample.pos.X, sample.pos.Y, sample.pos.Z,
                    static_cast<unsigned long long>(sample.seq));
        }
      }
      PositionEntry& entry = g_state.positions[sample.component];
      if (entry.seq != 0u && sample.seq < entry.seq) continue;
      entry.pos = sample.pos;
      entry.seq = sample.seq;
      entry.tsc = sample.tsc;
      entry.received_ms = now_ms;
      entry.pid = pid;
      entry.player_linked = linked;
    }
  }
  for (std::size_t i = 0u; i < 4u; ++i) {
    if (category_events[i] != 0u) {
      g_events_by[i].fetch_add(category_events[i], std::memory_order_relaxed);
    }
  }
  if (player_events) {
    g_events_player.fetch_add(player_events, std::memory_order_relaxed);
  }
  if (other_events) {
    g_events_other.fetch_add(other_events, std::memory_order_relaxed);
  }
}

struct CounterSnapshot {
  std::uint64_t requests = 0;
  std::uint64_t hits = 0;
  std::uint64_t misses = 0;
  std::uint64_t stale = 0;
  std::uint64_t fallbacks = 0;
  std::uint64_t polls = 0;
  std::uint64_t poll_errors = 0;
  std::uint64_t events = 0;
  std::uint64_t events_player = 0;
  std::uint64_t events_other = 0;
  std::uint64_t events_rejected = 0;
  std::uint64_t reject_capture = 0;
  std::uint64_t reject_pid = 0;
  std::uint64_t reject_target = 0;
  std::uint64_t reject_unpaired = 0;
  std::uint64_t reject_no_entry = 0;
  std::uint64_t reject_no_xmm = 0;
  std::uint64_t reject_decode = 0;
  std::uint64_t reject_parse = 0;
  std::uint64_t reject_rdx = 0;
  std::uint64_t reject_component = 0;
  std::uint64_t reject_pos_bad = 0;
  std::uint64_t reject_pos_zero = 0;
  std::array<std::uint64_t, 4> events_by{};
  std::array<std::uint64_t, 4> requests_by{};
  std::array<std::uint64_t, 4> hits_by{};
  std::array<std::uint64_t, 4> misses_by{};
  std::array<std::uint64_t, 4> stale_by{};
  std::array<std::uint64_t, 4> hit_age_buckets{};
  std::uint64_t hit_age_sum_ms = 0;
  std::uint64_t dropped = 0;
  std::uint64_t poll_time_ns = 0;
  std::uint64_t roster_reads = 0;
  std::uint64_t owner_reads = 0;
  std::uint64_t roster_ns = 0;
  std::uint64_t process_ns = 0;
};

CounterSnapshot ReadCounters() {
  CounterSnapshot snap;
  snap.requests = g_requests.load(std::memory_order_relaxed);
  snap.hits = g_hits.load(std::memory_order_relaxed);
  snap.misses = g_misses.load(std::memory_order_relaxed);
  snap.stale = g_stale.load(std::memory_order_relaxed);
  snap.fallbacks = g_fallbacks.load(std::memory_order_relaxed);
  snap.polls = g_polls.load(std::memory_order_relaxed);
  snap.poll_errors = g_poll_errors.load(std::memory_order_relaxed);
  snap.events = g_events.load(std::memory_order_relaxed);
  snap.events_player = g_events_player.load(std::memory_order_relaxed);
  snap.events_other = g_events_other.load(std::memory_order_relaxed);
  snap.events_rejected = g_events_rejected.load(std::memory_order_relaxed);
  snap.reject_capture = g_reject_capture_id.load(std::memory_order_relaxed);
  snap.reject_pid = g_reject_pid.load(std::memory_order_relaxed);
  snap.reject_target = g_reject_target.load(std::memory_order_relaxed);
  snap.reject_unpaired = g_reject_unpaired.load(std::memory_order_relaxed);
  snap.reject_no_entry = g_reject_no_entry.load(std::memory_order_relaxed);
  snap.reject_no_xmm = g_reject_no_xmm.load(std::memory_order_relaxed);
  snap.reject_decode = g_reject_decode.load(std::memory_order_relaxed);
  snap.reject_parse = g_reject_parse.load(std::memory_order_relaxed);
  snap.reject_rdx = g_reject_rdx.load(std::memory_order_relaxed);
  snap.reject_component = g_reject_component.load(std::memory_order_relaxed);
  snap.reject_pos_bad = g_reject_pos_bad.load(std::memory_order_relaxed);
  snap.reject_pos_zero = g_reject_pos_zero.load(std::memory_order_relaxed);
  for (std::size_t i = 0u; i < 4u; ++i) {
    snap.events_by[i] = g_events_by[i].load(std::memory_order_relaxed);
    snap.requests_by[i] =
        g_requests_by[i].load(std::memory_order_relaxed);
    snap.hits_by[i] = g_hits_by[i].load(std::memory_order_relaxed);
    snap.misses_by[i] = g_misses_by[i].load(std::memory_order_relaxed);
    snap.stale_by[i] = g_stale_by[i].load(std::memory_order_relaxed);
    snap.hit_age_buckets[i] =
        g_hit_age_buckets[i].load(std::memory_order_relaxed);
  }
  snap.hit_age_sum_ms = g_hit_age_sum_ms.load(std::memory_order_relaxed);
  snap.dropped = g_dropped_events.load(std::memory_order_relaxed);
  snap.poll_time_ns = g_poll_time_ns.load(std::memory_order_relaxed);
  snap.roster_reads = g_roster_reads.load(std::memory_order_relaxed);
  snap.owner_reads = g_owner_reads.load(std::memory_order_relaxed);
  snap.roster_ns = g_roster_ns.load(std::memory_order_relaxed);
  snap.process_ns = g_process_ns.load(std::memory_order_relaxed);
  return snap;
}

std::uint64_t Delta(std::uint64_t now, std::uint64_t before) {
  return now >= before ? now - before : 0u;
}

void LogStats(std::uint32_t pid, std::uint64_t capture_id,
              std::uint64_t target, std::uint64_t elapsed_ms,
              CounterSnapshot& prev) {
  if (elapsed_ms == 0u) elapsed_ms = 1u;
  const CounterSnapshot cur = ReadCounters();
  const std::uint64_t d_requests = Delta(cur.requests, prev.requests);
  const std::uint64_t d_hits = Delta(cur.hits, prev.hits);
  const std::uint64_t d_misses = Delta(cur.misses, prev.misses);
  const std::uint64_t d_stale = Delta(cur.stale, prev.stale);
  const std::uint64_t d_fallback = Delta(cur.fallbacks, prev.fallbacks);
  const std::uint64_t d_polls = Delta(cur.polls, prev.polls);
  const std::uint64_t d_errors = Delta(cur.poll_errors, prev.poll_errors);
  const std::uint64_t d_events = Delta(cur.events, prev.events);
  const std::uint64_t d_player = Delta(cur.events_player, prev.events_player);
  const std::uint64_t d_other = Delta(cur.events_other, prev.events_other);
  const std::uint64_t d_rejected =
      Delta(cur.events_rejected, prev.events_rejected);
  const std::uint64_t d_rej_capture =
      Delta(cur.reject_capture, prev.reject_capture);
  const std::uint64_t d_rej_pid = Delta(cur.reject_pid, prev.reject_pid);
  const std::uint64_t d_rej_target =
      Delta(cur.reject_target, prev.reject_target);
  const std::uint64_t d_rej_unpaired =
      Delta(cur.reject_unpaired, prev.reject_unpaired);
  const std::uint64_t d_rej_no_entry =
      Delta(cur.reject_no_entry, prev.reject_no_entry);
  const std::uint64_t d_rej_no_xmm =
      Delta(cur.reject_no_xmm, prev.reject_no_xmm);
  const std::uint64_t d_rej_decode =
      Delta(cur.reject_decode, prev.reject_decode);
  const std::uint64_t d_rej_parse =
      Delta(cur.reject_parse, prev.reject_parse);
  const std::uint64_t d_rej_rdx =
      Delta(cur.reject_rdx, prev.reject_rdx);
  const std::uint64_t d_rej_component =
      Delta(cur.reject_component, prev.reject_component);
  const std::uint64_t d_rej_pos_bad =
      Delta(cur.reject_pos_bad, prev.reject_pos_bad);
  const std::uint64_t d_rej_pos_zero =
      Delta(cur.reject_pos_zero, prev.reject_pos_zero);
  const std::uint64_t d_dropped = Delta(cur.dropped, prev.dropped);
  const std::uint64_t d_poll_ns =
      Delta(cur.poll_time_ns, prev.poll_time_ns);
  const std::uint64_t d_roster_reads =
      Delta(cur.roster_reads, prev.roster_reads);
  const std::uint64_t d_owner_reads =
      Delta(cur.owner_reads, prev.owner_reads);
  const std::uint64_t d_roster_ns =
      Delta(cur.roster_ns, prev.roster_ns);
  const std::uint64_t d_process_ns =
      Delta(cur.process_ns, prev.process_ns);
  const std::uint64_t max_ns =
      g_poll_max_ns.exchange(0u, std::memory_order_relaxed);
  const std::uint64_t hit_age_max_ms =
      g_hit_age_max_ms.exchange(0u, std::memory_order_relaxed);
  const std::array<std::uint64_t, 4> prev_events_by = prev.events_by;
  const std::uint64_t d_hit_age_sum =
      Delta(cur.hit_age_sum_ms, prev.hit_age_sum_ms);
  prev = cur;

  const double elapsed_s = static_cast<double>(elapsed_ms) / 1000.0;
  const double poll_avg_ms =
      d_polls ? (static_cast<double>(d_poll_ns) /
                 static_cast<double>(d_polls) / 1.0e6)
              : 0.0;
  const double poll_max_ms = static_cast<double>(max_ns) / 1.0e6;

  std::size_t players = 0u, components = 0u, positions = 0u;
  {
    std::lock_guard<std::mutex> lock(g_state_mutex);
    players = g_state.players.size();
    components = g_state.component_to_pawn.size();
    positions = g_state.positions.size();
  }
  LOG_DEBUG(
      "位置捕获",
      "周期统计：PID=%u 捕获ID=%llu 目标=0x%llX 出口=%u 玩家=%zu 组件=%zu 缓存=%zu | "
      "轮询/秒=%.1f 成功=%llu 错误=%llu 平均=%.3fms 最大=%.3fms | "
      "事件/秒=%.1f 玩家事件/秒=%.1f 其他事件/秒=%.1f 已拒绝=%llu 丢弃=%llu(+%llu) | "
      "请求/秒=%.1f 命中/秒=%.1f 命中率=%.1f%% 回退/秒=%.1f | "
      "累计[轮询=%llu 请求=%llu 命中=%llu 未命中=%llu 过期=%llu 回退=%llu] 最后序号=%llu。",
      pid, static_cast<unsigned long long>(capture_id),
      static_cast<unsigned long long>(target), g_exit_count.load(),
      players, components, positions,
      static_cast<double>(d_polls) / elapsed_s,
      static_cast<unsigned long long>(d_polls - d_errors),
      static_cast<unsigned long long>(d_errors), poll_avg_ms, poll_max_ms,
      static_cast<double>(d_events) / elapsed_s,
      static_cast<double>(d_player) / elapsed_s,
      static_cast<double>(d_other) / elapsed_s,
      static_cast<unsigned long long>(d_rejected),
      static_cast<unsigned long long>(cur.dropped),
      static_cast<unsigned long long>(d_dropped),
      static_cast<double>(d_requests) / elapsed_s,
      static_cast<double>(d_hits) / elapsed_s,
      d_requests ? (100.0 * static_cast<double>(d_hits) /
                    static_cast<double>(d_requests))
                 : 0.0,
      static_cast<double>(d_fallback) / elapsed_s,
      static_cast<unsigned long long>(cur.polls),
      static_cast<unsigned long long>(cur.requests),
      static_cast<unsigned long long>(cur.hits),
      static_cast<unsigned long long>(cur.misses),
      static_cast<unsigned long long>(cur.stale),
      static_cast<unsigned long long>(cur.fallbacks),
      static_cast<unsigned long long>(g_last_seq.load()));
  LOG_DEBUG(
      "位置捕获",
      "性能成本：名册读取/秒=%.1f 名册耗时=%.2fms 所有者探测/秒=%.1f "
      "解析耗时=%.2fms 轮询占用=%.1f%% 命中数据年龄平均=%.1fms 最大=%llums。",
      static_cast<double>(d_roster_reads) / elapsed_s,
      static_cast<double>(d_roster_ns) / 1.0e6,
      static_cast<double>(d_owner_reads) / elapsed_s,
      static_cast<double>(d_process_ns) / 1.0e6,
      100.0 * (static_cast<double>(d_poll_ns + d_roster_ns + d_process_ns) /
               (static_cast<double>(elapsed_ms) * 1.0e6)),
      d_hits ? static_cast<double>(d_hit_age_sum) /
                   static_cast<double>(d_hits)
             : 0.0,
      static_cast<unsigned long long>(hit_age_max_ms));
  for (int i = 0; i < 4; ++i) {
    const std::uint64_t req = cur.requests_by[i];
    const std::uint64_t hit = cur.hits_by[i];
    const std::uint64_t ev = cur.events_by[i];
    if (req != 0u || hit != 0u || ev != 0u) {
      LOG_DEBUG("位置捕获",
                "路径[%d]：事件/秒=%.1f 请求=%llu 命中=%llu 未命中=%llu "
                "过期=%llu 命中率=%.1f%%。",
                   i,
                   static_cast<double>(Delta(ev, prev_events_by[i])) /
                       elapsed_s,
                   static_cast<unsigned long long>(req),
                   static_cast<unsigned long long>(hit),
                   static_cast<unsigned long long>(cur.misses_by[i]),
                   static_cast<unsigned long long>(cur.stale_by[i]),
                   req ? 100.0 * static_cast<double>(hit) /
                             static_cast<double>(req)
                       : 0.0);
    }
  }
  if (d_rejected != 0u) {
    LOG_DEBUG("位置捕获",
              "拒绝明细：捕获ID=%llu PID=%llu 目标=%llu 未配对=%llu "
              "无名称项=%llu 无XMM=%llu 解码=%llu 解析=%llu RDX=%llu "
              "组件=%llu 坐标异常=%llu 坐标为零=%llu。",
                 static_cast<unsigned long long>(d_rej_capture),
                 static_cast<unsigned long long>(d_rej_pid),
                 static_cast<unsigned long long>(d_rej_target),
                 static_cast<unsigned long long>(d_rej_unpaired),
                 static_cast<unsigned long long>(d_rej_no_entry),
                 static_cast<unsigned long long>(d_rej_no_xmm),
                 static_cast<unsigned long long>(d_rej_decode),
                 static_cast<unsigned long long>(d_rej_parse),
                 static_cast<unsigned long long>(d_rej_rdx),
                 static_cast<unsigned long long>(d_rej_component),
                 static_cast<unsigned long long>(d_rej_pos_bad),
                 static_cast<unsigned long long>(d_rej_pos_zero));
    for (auto& counter : g_reject_sample_logs) {
      counter.store(0u, std::memory_order_relaxed);
    }
  }
  (void)d_misses;
  (void)d_stale;
}

// 捕获线程的唯一职责是维持探针生命周期并拉取事件。安装、失效重试、世界切换
// 后的队列排空以及玩家名册刷新均在这里串行完成，读线程无需等待这些操作。
void ThreadMain() {
  const Config cfg = GetConfig();
  std::vector<std::uint8_t> buffer(atk_xstate::kCapMaxPollBytes);
  bool installed = false;
  bool paused_cleanup = false;
  bool dropped_baseline_set = false;
  std::uint64_t capture_id = 0u;
  std::uint32_t installed_pid = 0u;
  std::uint64_t installed_base = 0u;
  std::uint64_t last_seq = 0u;
  std::uint64_t next_install_ms = 0u;
  std::uint64_t last_roster_ms = 0u;
  std::uint64_t last_prune_ms = 0u;
  std::uint64_t last_log_ms = MonotonicMs();
  bool unavailable_logged = false;
  CounterSnapshot log_prev{};

  std::uint64_t next_remove_ms = 0u;
  const auto reset_capture_state = [&]() {
    installed = false;
    g_installed.store(false, std::memory_order_release);
    g_capture_id.store(0u, std::memory_order_release);
    capture_id = 0u;
    installed_pid = 0u;
    installed_base = 0u;
    last_seq = 0u;
    dropped_baseline_set = false;
    next_install_ms = 0u;
    last_roster_ms = 0u;
    last_prune_ms = 0u;
  };
  const auto try_remove_capture = [&]() -> bool {
    if (!installed) return true;
    if (RemoveCapture(installed_pid, capture_id, true)) {
      reset_capture_state();
      next_remove_ms = 0u;
      return true;
    }
    // 保留捕获组 ID 并延后重试，避免一次移除失败就永久遗失内核侧探针。
    next_remove_ms = MonotonicMs() + 1000u;
    return false;
  };

  while (!g_stop.load(std::memory_order_acquire)) {
    if (!g_acquisition_allowed.load(std::memory_order_acquire)) {
      const std::uint64_t now = MonotonicMs();
      if (installed) {
        if (now >= next_remove_ms) (void)try_remove_capture();
      }
      if (!paused_cleanup) {
        ClearRuntimeCache();
        paused_cleanup = true;
      }
      WaitForNext(20u);
      continue;
    }
    paused_cleanup = false;
    const std::uint32_t pid = g_desired_pid.load(std::memory_order_relaxed);
    const std::uint64_t base = g_desired_base.load(std::memory_order_relaxed);
    const std::uint64_t world =
        g_desired_world.load(std::memory_order_relaxed);
    const std::uint64_t now = MonotonicMs();
    if (pid == 0u || base == 0u) {
      if (installed && now >= next_remove_ms) {
        (void)try_remove_capture();
      }
      WaitForNext(20u);
      continue;
    }
    if (installed && (pid != installed_pid || base != installed_base)) {
      if (now < next_remove_ms) {
        WaitForNext(20u);
        continue;
      }
      if (!try_remove_capture()) {
        WaitForNext(50u);
        continue;
      }
    }
    if (!installed) {
      if (now >= next_install_ms) {
        if (!atk_xstate::CaptureAvailable()) {
          if (!unavailable_logged) {
            LOG_WARN("位置捕获",
                     "当前设备尚不支持 ATK 捕获探针（需要捕获导出、VT 及非 L2 设备串）。");
            unavailable_logged = true;
          }
          next_install_ms = now + 5000u;
        } else {
          std::uint64_t new_id = 0u;
          if (InstallCapture(pid, base, &new_id)) {
            installed = true;
            capture_id = new_id;
            installed_pid = pid;
            installed_base = base;
            last_seq = 0u;
            dropped_baseline_set = false;
            g_last_seq.store(0u, std::memory_order_relaxed);
            g_installed_pid.store(pid, std::memory_order_relaxed);
            g_target_address.store(base + position_current::DispatcherRva,
                                   std::memory_order_relaxed);
            g_exit_count.store(kExitCount, std::memory_order_relaxed);
            g_capture_id.store(capture_id, std::memory_order_relaxed);
            g_installed.store(true, std::memory_order_release);
            unavailable_logged = false;
            last_roster_ms = 0u;
            last_prune_ms = 0u;
            next_install_ms = 0u;
            if (!g_acquisition_allowed.load(std::memory_order_acquire)) {
              // 场景在安装期间关闭：回到循环顶部由统一的重试清理逻辑处理。
              continue;
            }
          } else {
            next_install_ms = now + 10000u;
          }
        }
      }
      if (!installed) {
        WaitForNext(20u);
        continue;
      }
    }

    if (g_reset_pending.exchange(false, std::memory_order_acq_rel)) {
      // Discard queued events produced before the world change so recycled
      // actor/component addresses cannot leak old-match positions.
      for (int attempt = 0; attempt < cfg.drain_max_polls; ++attempt) {
        if (g_stop.load(std::memory_order_acquire) ||
            !g_acquisition_allowed.load(std::memory_order_acquire)) {
          break;
        }
        RawPoll drained =
            PollOnce(capture_id, installed_pid, last_seq, buffer);
        if (!drained.ok) break;
        if (drained.info.last_seq > last_seq) {
          last_seq = drained.info.last_seq;
        }
        if (!drained.info.more_available) break;
      }
      g_last_seq.store(last_seq, std::memory_order_relaxed);
      ClearRuntimeCache();
      last_roster_ms = 0u;
      last_prune_ms = 0u;
    }

    if (now - last_roster_ms >=
        static_cast<std::uint64_t>(cfg.roster_ms)) {
      RefreshPlayerRoster(installed_pid, world);
      last_roster_ms = now;
    }
    if (now - last_prune_ms >= 1000u) {
      PrunePositions(now);
      last_prune_ms = now;
    }

    const std::uint64_t target = base + position_current::DispatcherRva;
    bool more = true;
    bool poll_failed = false;
    int polls_this_round = 0;
    while (more && polls_this_round < 8 &&
           !g_stop.load(std::memory_order_acquire) &&
           g_acquisition_allowed.load(std::memory_order_acquire)) {
      RawPoll poll =
          PollOnce(capture_id, installed_pid, last_seq, buffer);
      ++polls_this_round;
      if (!g_acquisition_allowed.load(std::memory_order_acquire)) {
        break;
      }
      if (!poll.ok) {
        poll_failed = true;
        const std::uint32_t nt =
            static_cast<std::uint32_t>(poll.status.kernel_ntstatus);
        if (nt == kStatusNotFound || nt == kStatusNotSupported ||
            nt == kStatusDeviceNotReady ||
            poll.status.transport_error != 0u) {
          // Capture group was lost (driver restart/VT toggle/etc.). Drop the
          // local install state and reinstall after a short backoff.
          reset_capture_state();
          next_install_ms = MonotonicMs() + 2000u;
          LogStatus("轮询捕获事件", target, poll.status);
        }
        break;
      }
      if (poll.info.last_seq > last_seq) {
        last_seq = poll.info.last_seq;
      }
      g_last_seq.store(last_seq, std::memory_order_relaxed);
      g_dropped_events.store(poll.info.dropped_events,
                             std::memory_order_relaxed);
      if (!dropped_baseline_set) {
        // DroppedEvents is a global driver counter that includes drops from
        // earlier capture groups; use its first observed value as baseline.
        log_prev.dropped = poll.info.dropped_events;
        dropped_baseline_set = true;
      }
      if (poll.info.payload_bytes > 0u && poll.info.event_count > 0u) {
        const auto process_start = std::chrono::steady_clock::now();
        ProcessPollPayload(buffer.data(), poll.info.payload_bytes,
                           poll.info.event_count, capture_id, installed_pid,
                           world, target);
        g_process_ns.fetch_add(
            static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::nanoseconds>(
                    std::chrono::steady_clock::now() - process_start)
                    .count()),
            std::memory_order_relaxed);
      }
      more = poll.info.more_available != 0u;
    }
    if (poll_failed) {
      WaitForNext(50u);
      continue;
    }

    const std::uint64_t log_now = MonotonicMs();
    if (log_now - last_log_ms >=
        static_cast<std::uint64_t>(cfg.log_ms)) {
      LogStats(installed_pid, capture_id, target, log_now - last_log_ms,
               log_prev);
      last_log_ms = log_now;
    }
    const std::uint64_t wait_ms = atk_event_bus::AreInputNotificationsActive()
        ? std::max<std::uint64_t>(
              static_cast<std::uint64_t>(cfg.poll_ms), 50u)
        : static_cast<std::uint64_t>(cfg.poll_ms);
    WaitForNext(wait_ms);
  }

  if (installed) {
    RemoveCapture(installed_pid, capture_id, true);
  }
  g_installed.store(false, std::memory_order_release);
  g_capture_id.store(0u, std::memory_order_release);
}

void EnsureThreadStarted() {
  if (g_thread_started.load(std::memory_order_acquire)) return;
  std::lock_guard<std::mutex> lock(g_thread_mutex);
  if (g_thread_started.load(std::memory_order_acquire)) return;
  g_stop.store(false, std::memory_order_release);
  (void)atk_event_bus::SetChannelNotification(
      atk_event_bus::kEventChannelCapture, &OnEventBusCapture, nullptr);
  try {
    g_thread = std::thread(ThreadMain);
    g_thread_started.store(true, std::memory_order_release);
  } catch (...) {
    (void)atk_event_bus::ClearChannelNotification(
        atk_event_bus::kEventChannelCapture, &OnEventBusCapture, nullptr);
    g_thread_started.store(false, std::memory_order_release);
  }
}

}  // namespace

// 读侧入口：先确保捕获线程已启动，再在锁内检查组件映射、PID 和 TTL。
// 坐标值复制到调用方缓冲区后立即释放锁；未命中或样本失效时返回 false。
bool ReadComponentFromCapture(std::uint64_t component, std::uint32_t pid,
                              std::uint64_t base, std::uint64_t world,
                              FVector& position) {
  const Config& cfg = GetConfig();
  if (!cfg.enabled || !g_acquisition_allowed.load(std::memory_order_acquire) ||
      !mem::UseAtk() || pid == 0u || base == 0u) {
    return false;
  }
  if (component < 0x10000ULL || component > 0x7FFFFFFFFFFFULL ||
      (component & 7ULL) != 0ULL) {
    return false;
  }
  if (g_desired_world.load(std::memory_order_acquire) != world) {
    OnWorldChanged(world);
  }
  g_desired_pid.store(pid, std::memory_order_relaxed);
  g_desired_base.store(base, std::memory_order_relaxed);
  if (!g_acquisition_allowed.load(std::memory_order_acquire)) return false;
  EnsureThreadStarted();
  if (!g_thread_started.load(std::memory_order_acquire)) return false;

  g_requests.fetch_add(1u, std::memory_order_relaxed);
  const std::uint64_t now = MonotonicMs();
  std::lock_guard<std::mutex> lock(g_state_mutex);
  if (!g_acquisition_allowed.load(std::memory_order_acquire)) return false;
  const int category = [&]() {
    const auto link = g_state.component_to_pawn.find(component);
    if (link == g_state.component_to_pawn.end()) return 3;
    const auto player = g_state.players.find(link->second);
    if (player == g_state.players.end()) return 3;
    if (player->second.root == component) return 0;
    if (player->second.mesh == component) return 1;
    return 2;
  }();
  g_requests_by[category].fetch_add(1u, std::memory_order_relaxed);
  if (DebugEnabled() && category == 0) {
    static std::atomic<std::uint32_t> dbg{0};
    if (dbg.fetch_add(1u, std::memory_order_relaxed) < 6u) {
      const auto link = g_state.component_to_pawn.find(component);
      const auto player =
          link != g_state.component_to_pawn.end()
              ? g_state.players.find(link->second)
              : g_state.players.end();
      LOG_DEBUG("位置捕获",
                "处理坐标请求：组件=0x%llX 所属 Pawn=0x%llX 根组件=0x%llX "
                "网格组件=0x%llX 已缓存=%d。",
                   static_cast<unsigned long long>(component),
                   static_cast<unsigned long long>(
                       link != g_state.component_to_pawn.end()
                           ? link->second
                           : 0ULL),
                   static_cast<unsigned long long>(
                       player != g_state.players.end()
                           ? player->second.root
                           : 0ULL),
                   static_cast<unsigned long long>(
                       player != g_state.players.end()
                           ? player->second.mesh
                           : 0ULL),
                   g_state.positions.find(component) !=
                       g_state.positions.end());
    }
  }
  const auto it = g_state.positions.find(component);
  if (it == g_state.positions.end()) {
    g_misses.fetch_add(1u, std::memory_order_relaxed);
    g_misses_by[category].fetch_add(1u, std::memory_order_relaxed);
    return false;
  }
  const PositionEntry& entry = it->second;
  if (entry.pid != pid || now < entry.received_ms ||
      now - entry.received_ms >
          static_cast<std::uint64_t>(cfg.ttl_ms)) {
    g_stale.fetch_add(1u, std::memory_order_relaxed);
    g_stale_by[category].fetch_add(1u, std::memory_order_relaxed);
    return false;
  }
  const float x = entry.pos.X;
  const float y = entry.pos.Y;
  const float z = entry.pos.Z;
  if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) ||
      !ValidCapturedPosition(x, y, z)) {
    g_misses.fetch_add(1u, std::memory_order_relaxed);
    g_misses_by[category].fetch_add(1u, std::memory_order_relaxed);
    return false;
  }
  position = entry.pos;
  const std::uint64_t age_ms = now - entry.received_ms;
  g_hit_age_sum_ms.fetch_add(age_ms, std::memory_order_relaxed);
  std::uint64_t prev_age_max =
      g_hit_age_max_ms.load(std::memory_order_relaxed);
  while (age_ms > prev_age_max &&
         !g_hit_age_max_ms.compare_exchange_weak(
             prev_age_max, age_ms, std::memory_order_relaxed)) {
  }
  const std::size_t age_bucket =
      age_ms < 16u ? 0u : age_ms < 33u ? 1u : age_ms < 66u ? 2u : 3u;
  g_hit_age_buckets[age_bucket].fetch_add(1u, std::memory_order_relaxed);
  g_hits.fetch_add(1u, std::memory_order_relaxed);
  g_hits_by[category].fetch_add(1u, std::memory_order_relaxed);
  return true;
}

void NoteLocalFallback() {
  if (g_thread_started.load(std::memory_order_acquire)) {
    g_fallbacks.fetch_add(1u, std::memory_order_relaxed);
  }
}

// 场景门控关闭时立即停用捕获组；读链路也会在进入前再次检查，避免在途安装
// 把大厅或靶场样本写进缓存。
void SetAcquisitionAllowed(bool allowed) {
  const bool previous =
      g_acquisition_allowed.exchange(allowed, std::memory_order_acq_rel);
  if (previous != allowed) {
    g_desired_pid.store(0u, std::memory_order_relaxed);
    g_desired_base.store(0u, std::memory_order_relaxed);
    g_desired_world.store(0u, std::memory_order_relaxed);
    // 暂停期间与恢复瞬间都必须丢弃在途事件，防止旧场景/旧世界样本在
    // 清理之后才提交到缓存。
    g_reset_pending.store(true, std::memory_order_release);
    ClearRuntimeCache();
  }
  if (previous != allowed) {
    g_wait_generation.fetch_add(1u, std::memory_order_acq_rel);
    g_cv.notify_all();
  }
}

// 世界地址变化意味着旧实体和组件可能已被回收；先清空可读缓存，再通知捕获线程
// 丢弃切换前已经排队的事件，防止旧坐标被关联到复用的新地址。
void OnWorldChanged(std::uint64_t world) {
  if (!GetConfig().enabled) return;
  if (g_desired_world.exchange(world, std::memory_order_acq_rel) == world) {
    return;
  }
  g_reset_pending.store(true, std::memory_order_release);
  ClearRuntimeCache();
  g_wait_generation.fetch_add(1u, std::memory_order_acq_rel);
  g_cv.notify_all();
}

void Shutdown() {
  std::lock_guard<std::mutex> lock(g_thread_mutex);
  if (!g_thread_started.load(std::memory_order_acquire)) return;
  g_stop.store(true, std::memory_order_release);
  g_cv.notify_all();
  if (g_thread.joinable()) g_thread.join();
  g_thread_started.store(false, std::memory_order_release);
  (void)atk_event_bus::ClearChannelNotification(
      atk_event_bus::kEventChannelCapture, &OnEventBusCapture, nullptr);
  g_desired_pid.store(0u, std::memory_order_relaxed);
  g_desired_base.store(0u, std::memory_order_relaxed);
}

Stats GetStats() {
  const Config& cfg = GetConfig();
  Stats stats;
  stats.enabled = cfg.enabled;
  stats.allowed = g_acquisition_allowed.load(std::memory_order_acquire);
  stats.started = g_thread_started.load(std::memory_order_acquire);
  stats.installed = g_installed.load(std::memory_order_acquire);
  stats.pid = g_installed_pid.load(std::memory_order_relaxed);
  stats.exit_count = g_exit_count.load(std::memory_order_relaxed);
  stats.capture_id = g_capture_id.load(std::memory_order_relaxed);
  stats.target_address = g_target_address.load(std::memory_order_relaxed);
  stats.last_seq = g_last_seq.load(std::memory_order_relaxed);
  stats.dropped_events = g_dropped_events.load(std::memory_order_relaxed);
  stats.polls = g_polls.load(std::memory_order_relaxed);
  stats.poll_errors = g_poll_errors.load(std::memory_order_relaxed);
  stats.events = g_events.load(std::memory_order_relaxed);
  stats.events_player = g_events_player.load(std::memory_order_relaxed);
  stats.events_other = g_events_other.load(std::memory_order_relaxed);
  stats.events_rejected = g_events_rejected.load(std::memory_order_relaxed);
  stats.requests = g_requests.load(std::memory_order_relaxed);
  stats.hits = g_hits.load(std::memory_order_relaxed);
  stats.misses = g_misses.load(std::memory_order_relaxed);
  stats.stale = g_stale.load(std::memory_order_relaxed);
  stats.fallbacks = g_fallbacks.load(std::memory_order_relaxed);
  std::lock_guard<std::mutex> lock(g_state_mutex);
  stats.players = g_state.players.size();
  stats.mapped_components = g_state.component_to_pawn.size();
  stats.cached_positions = g_state.positions.size();
  return stats;
}

}  // namespace position_capture
