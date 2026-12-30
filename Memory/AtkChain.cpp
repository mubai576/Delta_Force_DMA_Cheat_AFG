#include "AtkChain.h"
#include "AtkBackend.h"
#include "Mem.h"
#include "../Platform/Atk/AtkVmExitClient.h"

#include <Windows.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <limits>
#include <memory>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <vector>

// ATK 链式读取运行状态：缓存当前 VMM/LeechCore 句柄与 DTB，并把请求串行发送到驱动。
namespace {

struct RuntimeState {
  std::mutex mutex;
  VMM_HANDLE vmm = nullptr;
  DWORD pid = 0;
  HANDLE lc = nullptr;
  std::uint64_t dtb = 0;
  ULONGLONG dtbStamp = 0;
  ULONGLONG backoffUntil = 0;
  VMM_HANDLE dtbCacheVmm = nullptr;
  std::unordered_map<DWORD, std::uint64_t> dtbByPid;
};

std::atomic<std::uint64_t> g_runtimeGeneration{ 1u };
std::atomic<std::uint64_t> g_chainRequests{ 0u };
std::atomic<std::uint64_t> g_chainSuccesses{ 0u };
std::atomic<std::uint64_t> g_chainFailures{ 0u };
std::atomic<std::uint64_t> g_chainItems{ 0u };
std::atomic<std::uint64_t> g_chainBytes{ 0u };
std::atomic<std::uint64_t> g_physicalRequests{ 0u };
std::atomic<std::uint64_t> g_physicalSuccesses{ 0u };
std::atomic<std::uint64_t> g_physicalFailures{ 0u };
std::atomic<std::uint64_t> g_dtbQueries{ 0u };

// VMEXIT READ_CHAIN 由驱动按 ATK_KERNEL_CHAIN_MAX_ITEMS=64 校验，旧 LcCommand
// 路径仍是 256；预算常量集中在 AtkChainWire.h，便于单测校验。

RuntimeState& State() {
  static RuntimeState state;
  return state;
}

bool ChainDisabledByEnv() {
  static const bool disabled = []() {
    const char* value = std::getenv("AFG_ATK_CHAIN");
    if (!value || !value[0]) value = std::getenv("AFG_ATKF1_CHAIN");
    return value && value[0] && std::strcmp(value, "0") == 0;
  }();
  return disabled;
}

bool DirectVmExitConfigured() {
  atk_backend::Mode mode = atk_backend::Mode::Local;
  return mem::UseAtk() &&
         atk_backend::ClassifyDeviceSpec(
             atk_backend::DeviceSpec().c_str(), &mode) &&
         mode == atk_backend::Mode::Vmcall;
}

std::uint64_t QueryProcessDtb(VMM_HANDLE vmm, DWORD pid) {
  if (!vmm || !pid) return 0;
  VMMDLL_PROCESS_INFORMATION info{};
  info.magic = VMMDLL_PROCESS_INFORMATION_MAGIC;
  info.wVersion = VMMDLL_PROCESS_INFORMATION_VERSION;
  SIZE_T size = sizeof(info);
  if (!VMMDLL_ProcessGetInformation(vmm, pid, &info, &size)) return 0;
  return info.paDTB;
}

// Must be called with state.mutex held. Direct VMCALL keeps the DTB stable for
// the lifetime of a process, so it is queried once per PID instead of polling
// VMM every 500 ms. This is the only metadata query left on the direct path.
std::uint64_t CachedDtbLocked(RuntimeState& state, VMM_HANDLE vmm, DWORD pid) {
  if (!vmm || !pid) return 0;
  if (state.dtbCacheVmm != vmm) {
    state.dtbCacheVmm = vmm;
    state.dtbByPid.clear();
  }
  const auto existing = state.dtbByPid.find(pid);
  if (existing != state.dtbByPid.end()) return existing->second;
  const std::uint64_t queried = QueryProcessDtb(vmm, pid);
  g_dtbQueries.fetch_add(1u, std::memory_order_relaxed);
  if (queried != 0u) state.dtbByPid.emplace(pid, queried);
  return queried;
}

// Must be called with state.mutex held. Refreshes the LeechCore handle and
// DTB when the VMM handle / PID changed or the cached DTB is stale.
bool RefreshLocked(RuntimeState& state, VMM_HANDLE vmm, DWORD pid,
                   HANDLE* outLc, std::uint64_t* outDtb) {
  if (!vmm || !pid) return false;
  if (state.vmm != vmm) {
    state.vmm = vmm;
    state.lc = nullptr;
    state.dtb = 0;
    state.dtbStamp = 0;
    state.backoffUntil = 0;
    state.dtbCacheVmm = nullptr;
    state.dtbByPid.clear();
  }
  if (state.pid != pid) {
    state.pid = pid;
    state.lc = nullptr;
    state.dtb = 0;
    state.dtbStamp = 0;
    state.backoffUntil = 0;
  }
  if (DirectVmExitConfigured()) {
    state.lc = nullptr;
    state.dtb = CachedDtbLocked(state, vmm, pid);
    state.dtbStamp = GetTickCount64();
    if (outLc) *outLc = nullptr;
    if (outDtb) *outDtb = state.dtb;
    return state.dtb != 0u;
  }
  if (state.backoffUntil != 0 && GetTickCount64() < state.backoffUntil) {
    return false;
  }
  if (!state.lc) {
    ULONG64 value = 0;
    if (!VMMDLL_ConfigGet(vmm, VMMDLL_OPT_CORE_LEECHCORE_HANDLE, &value) ||
        value == 0) {
      return false;
    }
    state.lc = reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(value));
  }
  const ULONGLONG now = GetTickCount64();
  if (!state.dtb || state.dtbStamp == 0 || now - state.dtbStamp >= 500ULL) {
    state.dtb = QueryProcessDtb(vmm, pid);
    g_dtbQueries.fetch_add(1u, std::memory_order_relaxed);
    state.dtbStamp = now;
  }
  if (outLc) *outLc = state.lc;
  if (outDtb) *outDtb = state.dtb;
  return state.lc != nullptr && state.dtb != 0;
}

bool SnapshotRuntime(HANDLE* outLc, std::uint64_t* outDtb) {
  if (ChainDisabledByEnv() || !mem::UseAtk()) return false;
  const VMM_HANDLE vmm = DmaData::vHandle;
  const DWORD pid = static_cast<DWORD>(DmaData::PID);
  if (!vmm || !pid) return false;
  RuntimeState& state = State();
  std::lock_guard<std::mutex> lock(state.mutex);
  return RefreshLocked(state, vmm, pid, outLc, outDtb);
}

bool UseDirectVmExit() {
  return DirectVmExitConfigured();
}

bool ExecuteChainRequest(HANDLE lc,
                         const std::vector<std::uint8_t>& request,
                         std::vector<std::uint8_t>* response) {
  if (!response) return false;
  response->clear();

  PBYTE out_buf = nullptr;
  DWORD out_bytes = 0u;
  BOOL ok = FALSE;
  {
    std::lock_guard<std::mutex> command_lock(atk_chain::CommandLock());
    ok = LcCommand(
        lc, atk_chain::kLcCommandReadChain,
        static_cast<DWORD>(request.size()),
        const_cast<PBYTE>(request.data()), &out_buf, &out_bytes);
  }
  if (!ok || !out_buf || out_bytes == 0u) {
    if (out_buf) LcMemFree(out_buf);
    return false;
  }
  try {
    response->assign(
        out_buf, out_buf + static_cast<std::size_t>(out_bytes));
  } catch (...) {
    LcMemFree(out_buf);
    return false;
  }
  LcMemFree(out_buf);
  return true;
}

void MarkTransportFailure() {
  if (DirectVmExitConfigured()) return;
  RuntimeState& state = State();
  std::lock_guard<std::mutex> lock(state.mutex);
  state.backoffUntil = GetTickCount64() + 2000ULL;
}

struct Component {
  std::vector<std::size_t> indices;  // ascending original indices
  std::size_t totalBytes = 0u;
  std::uint64_t totalHops = 0u;
};

using atk_chain::Item;
using atk_chain::Result;

struct CoalescedJob {
  std::vector<Item> items;
  std::vector<Result> results;
  HANDLE lc = nullptr;
  std::uint64_t defaultDtb = 0u;
  std::uint64_t runtimeGeneration = 0u;
  std::uint64_t totalBytes = 0u;
  bool done = false;
  bool transportOk = false;
};

struct CoalescedQueue {
  std::mutex mutex;
  std::condition_variable cv;
  std::deque<std::shared_ptr<CoalescedJob>> pending;
  bool leaderActive = false;
};

struct CoalesceHint {
  std::size_t expectedCallers = 1u;
  std::uint32_t gatherWindowMicros = 0u;
};

thread_local CoalesceHint g_threadCoalesceHint;

CoalescedQueue& Queue() {
  static CoalescedQueue* queue = new CoalescedQueue();
  return *queue;
}

bool CanMergeCoalescedJob(const CoalescedJob& first,
                          const CoalescedJob& next,
                          std::size_t items,
                          std::uint64_t bytes) {
  return next.lc == first.lc &&
         next.defaultDtb == first.defaultDtb &&
         next.runtimeGeneration == first.runtimeGeneration &&
         next.items.size() <= atk_chain::kMaxItems - items &&
         next.totalBytes <= atk_chain::kMaxTotalBytes - bytes;
}

void GatherCoalescedPeers(CoalescedQueue& queue) {
  const std::size_t expected = g_threadCoalesceHint.expectedCallers;
  const std::uint32_t windowMicros = g_threadCoalesceHint.gatherWindowMicros;
  if (expected <= 1u || windowMicros == 0u) return;

  const auto deadline = std::chrono::steady_clock::now() +
                        std::chrono::microseconds(windowMicros);
  std::unique_lock<std::mutex> lock(queue.mutex);
  for (;;) {
    if (queue.pending.empty()) return;
    const auto& first = *queue.pending.front();
    std::size_t compatibleJobs = 0u;
    std::size_t compatibleItems = 0u;
    std::uint64_t compatibleBytes = 0u;
    bool blockedByIncompatible = false;
    for (const auto& pending : queue.pending) {
      if (compatibleJobs == 0u) {
        compatibleJobs = 1u;
        compatibleItems = pending->items.size();
        compatibleBytes = pending->totalBytes;
      } else if (CanMergeCoalescedJob(
                     first, *pending, compatibleItems, compatibleBytes)) {
        ++compatibleJobs;
        compatibleItems += pending->items.size();
        compatibleBytes += pending->totalBytes;
      } else {
        blockedByIncompatible = true;
        break;
      }
      if (compatibleJobs >= expected ||
          compatibleItems >= atk_chain::kMaxItems ||
          compatibleBytes >= atk_chain::kMaxTotalBytes) {
        break;
      }
    }
    if (compatibleJobs >= expected ||
        compatibleItems >= atk_chain::kMaxItems ||
        compatibleBytes >= atk_chain::kMaxTotalBytes ||
        blockedByIncompatible ||
        std::chrono::steady_clock::now() >= deadline) {
      return;
    }
    lock.unlock();
    std::this_thread::yield();
    lock.lock();
  }
}

bool ExecuteCoalescedGroup(
    const std::vector<std::shared_ptr<CoalescedJob>>& jobs) {
  if (jobs.empty()) return false;
  const HANDLE lc = jobs.front()->lc;
  const std::uint64_t defaultDtb = jobs.front()->defaultDtb;
  // Jobs may have waited behind another backend command. Revalidate the
  // runtime after dequeue so backoff and session changes fail fast instead of
  // issuing work against a stale handle/DTB captured at enqueue time.
  HANDLE currentLc = nullptr;
  std::uint64_t currentDtb = 0u;
  if (!SnapshotRuntime(&currentLc, &currentDtb) ||
      currentLc != lc || currentDtb != defaultDtb ||
      g_runtimeGeneration.load(std::memory_order_acquire) !=
          jobs.front()->runtimeGeneration) {
    return false;
  }
  std::size_t totalItems = 0u;
  std::uint64_t totalBytes = 0u;
  for (const auto& job : jobs) {
    totalItems += job->items.size();
    totalBytes += job->totalBytes;
  }

  std::vector<Item> combined;
  combined.reserve(totalItems);
  for (const auto& job : jobs) {
    if (!atk_chain::AppendCoalescedBatch(
            job->items.data(), job->items.size(), &combined)) {
      return false;
    }
  }

  std::vector<std::uint8_t> request;
  if (!atk_chain::BuildRequest(
          combined.data(), combined.size(), defaultDtb, &request)) {
    MarkTransportFailure();
    return false;
  }

  PBYTE outBuf = nullptr;
  DWORD outBytes = 0u;
  BOOL ok = FALSE;
  {
    std::lock_guard<std::mutex> commandLock(atk_chain::CommandLock());
    mem::NoteBatchRead(combined.size(), totalBytes);
    ok = LcCommand(
        lc, atk_chain::kLcCommandReadChain,
        static_cast<DWORD>(request.size()),
        request.data(), &outBuf, &outBytes);
  }
  if (!ok) {
    if (outBuf) LcMemFree(outBuf);
    MarkTransportFailure();
    return false;
  }

  std::vector<Result> combinedResults(combined.size());
  bool parsed = false;
  if (outBuf && outBytes != 0u) {
    parsed = atk_chain::ParseResponse(
        outBuf, static_cast<std::size_t>(outBytes),
        combined.data(), combined.size(), combinedResults.data());
  }
  if (outBuf) LcMemFree(outBuf);
  if (!parsed) {
    MarkTransportFailure();
    return false;
  }

  std::size_t offset = 0u;
  for (const auto& job : jobs) {
    job->results.assign(
        combinedResults.begin() + static_cast<std::ptrdiff_t>(offset),
        combinedResults.begin() +
            static_cast<std::ptrdiff_t>(offset + job->items.size()));
    offset += job->items.size();
  }
  return true;
}

}  // namespace

namespace atk_chain {

CoalesceScope::CoalesceScope(std::size_t expectedCallers,
                             std::uint32_t gatherWindowMicros)
    : previousExpectedCallers_(g_threadCoalesceHint.expectedCallers),
      previousGatherWindowMicros_(
          g_threadCoalesceHint.gatherWindowMicros) {
  g_threadCoalesceHint.expectedCallers =
      expectedCallers > 1u ? expectedCallers : 1u;
  g_threadCoalesceHint.gatherWindowMicros =
      expectedCallers > 1u ? gatherWindowMicros : 0u;
}

CoalesceScope::~CoalesceScope() {
  g_threadCoalesceHint.expectedCallers = previousExpectedCallers_;
  g_threadCoalesceHint.gatherWindowMicros =
      previousGatherWindowMicros_;
}

std::mutex& CommandLock() {
  static std::mutex mutex;
  return mutex;
}

bool Available() {
  return SnapshotRuntime(nullptr, nullptr);
}

bool DirectVmExitEnabled() {
  return DirectVmExitConfigured();
}

void Reset() {
  RuntimeState& state = State();
  std::lock_guard<std::mutex> lock(state.mutex);
  state.vmm = nullptr;
  state.pid = 0;
  state.lc = nullptr;
  state.dtb = 0;
  state.dtbStamp = 0;
  state.backoffUntil = 0;
  state.dtbCacheVmm = nullptr;
  state.dtbByPid.clear();
  g_runtimeGeneration.fetch_add(1u, std::memory_order_release);
}

std::uint64_t CurrentDtb() {
  std::uint64_t dtb = 0;
  if (!SnapshotRuntime(nullptr, &dtb)) return 0;
  return dtb;
}

bool ReadBatch(Item* items, std::size_t count, Result* results) {
  if (!items || !results) return false;
  if (count == 0u) return true;
  for (std::size_t i = 0; i < count; ++i) results[i] = Result{};

  const bool direct_vmexit = UseDirectVmExit();
  const std::size_t max_items =
      direct_vmexit ? atk_chain::kVmExitMaxItems : kMaxItems;
  const std::uint64_t max_total_hops =
      direct_vmexit ? 128ULL : (std::numeric_limits<std::uint64_t>::max)();
  // VMEXIT 响应必须装进 64KB mailbox：32B 传输头 + 16B 链头 + 24B/项结果 + 数据。
  // 预算随实际项数变化，单条 64KB 级读取也能一次完成。
  const auto fits_chunk = [direct_vmexit](std::size_t item_count,
                                          std::uint64_t bytes) {
    if (!direct_vmexit) return bytes <= kMaxTotalBytes;
    return item_count <= atk_chain::kVmExitMaxItems &&
           bytes <= atk_chain::VmExitChainDataBudget(item_count);
  };

  // Validate items and compute their parent/child tree root. Invalid items
  // (including children of invalid parents) are reported individually.
  std::vector<bool> invalid(count, false);
  std::vector<std::size_t> roots(count, 0u);
  std::vector<std::size_t> validIndices;
  validIndices.reserve(count);
  for (std::size_t i = 0; i < count; ++i) {
    const Item& item = items[i];
    bool ok = IsValidItem(item);
    std::size_t root = i;
    if (ok && HasParent(item)) {
      const std::size_t parent = static_cast<std::size_t>(item.parentIndex);
      if (parent >= i || invalid[parent]) {
        ok = false;
      } else {
        root = roots[parent];
      }
    }
    if (!ok) {
      invalid[i] = true;
      results[i].status = kStatusInvalidParam;
      continue;
    }
    roots[i] = root;
    validIndices.push_back(i);
  }
  if (validIndices.empty()) return true;

  bool needs_default_dtb = false;
  for (const std::size_t index : validIndices) {
    const Item& item = items[index];
    if (!HasParent(item) && (item.flags & kFlagVirtual) != 0u &&
        item.dtb == 0u) {
      needs_default_dtb = true;
      break;
    }
  }
  HANDLE lc = nullptr;
  std::uint64_t defaultDtb = 0;
  if ((!direct_vmexit || needs_default_dtb) &&
      (!SnapshotRuntime(&lc, &defaultDtb) || (!direct_vmexit && !lc))) {
    return false;
  }

  // Group whole parent/child trees into connected components so chunking can
  // never place a child in a different LcCommand batch than its parent.
  std::vector<Component> components;
  std::unordered_map<std::size_t, std::size_t> rootToComponent;
  for (const std::size_t index : validIndices) {
    const std::size_t root = roots[index];
    auto inserted = rootToComponent.emplace(root, components.size());
    if (inserted.second) components.push_back(Component{});
    Component& comp = components[inserted.first->second];
    comp.indices.push_back(index);
    comp.totalBytes += items[index].finalLength;
    comp.totalHops += items[index].hopCount;
  }

  std::vector<std::size_t> originalToLocal(count, count);
  std::vector<Item> chunkItems;
  std::vector<Result> chunkResults;
  std::vector<std::uint8_t> request;

  std::size_t componentPos = 0u;
  while (componentPos < components.size()) {
    std::size_t chunkCount = 0u;
    std::uint64_t chunkBytes = 0u;
    std::uint64_t chunkHops = 0u;
    std::vector<std::size_t> chunkOriginal;
    while (componentPos < components.size()) {
      const Component& comp = components[componentPos];
      const std::size_t comp_items = comp.indices.size();
      if (comp_items > max_items ||
          !fits_chunk(comp_items, comp.totalBytes) ||
          comp.totalHops > max_total_hops) {
        MarkTransportFailure();
        return false;
      }
      if (chunkCount != 0u) {
        const std::size_t combined_items = chunkCount + comp_items;
        const bool bytes_overflow =
            comp.totalBytes >
            (std::numeric_limits<std::uint64_t>::max)() - chunkBytes;
        if (combined_items > max_items || bytes_overflow ||
            !fits_chunk(combined_items, chunkBytes + comp.totalBytes) ||
            chunkHops + comp.totalHops > max_total_hops) {
          break;
        }
      }
      for (const std::size_t index : comp.indices) {
        originalToLocal[index] = chunkOriginal.size();
        chunkOriginal.push_back(index);
      }
      chunkCount += comp.indices.size();
      chunkBytes += comp.totalBytes;
      chunkHops += comp.totalHops;
      ++componentPos;
    }
    if (chunkCount == 0u) {
      MarkTransportFailure();
      return false;
    }

    chunkItems.clear();
    chunkItems.reserve(chunkCount);
    for (std::size_t local = 0u; local < chunkCount; ++local) {
      const std::size_t original = chunkOriginal[local];
      Item item = items[original];
      if (HasParent(item)) {
        const std::size_t parentOriginal =
            static_cast<std::size_t>(item.parentIndex);
        const std::size_t parentLocal = originalToLocal[parentOriginal];
        if (parentLocal >= local) {
          MarkTransportFailure();
          return false;
        }
        item.parentIndex = static_cast<std::int32_t>(parentLocal);
      } else {
        item.parentIndex = 0;
      }
      chunkItems.push_back(item);
    }
    for (const std::size_t original : chunkOriginal) {
      originalToLocal[original] = count;
    }
    mem::NoteBatchRead(chunkItems.size(), chunkBytes);
    chunkResults.assign(chunkCount, Result{});
    if (direct_vmexit) {
      if (!ApplyDefaultDtb(
              chunkItems.data(), chunkItems.size(), defaultDtb)) {
        MarkTransportFailure();
        return false;
      }
      // The VMCALL transport is provided by ATK.dll's ATKConnectVmExit
      // client; ATKReadChainBatch sends the batch through the VMEXIT mailbox
      // without touching the ATKd/IOCTL control plane.
      g_chainRequests.fetch_add(1u, std::memory_order_relaxed);
      if (!atk_vmexit::ReadChainBatch(
              chunkItems.data(), chunkItems.size(), chunkResults.data())) {
        g_chainFailures.fetch_add(1u, std::memory_order_relaxed);
        return false;
      }
      g_chainSuccesses.fetch_add(1u, std::memory_order_relaxed);
      g_chainItems.fetch_add(chunkItems.size(), std::memory_order_relaxed);
      g_chainBytes.fetch_add(chunkBytes, std::memory_order_relaxed);
    } else {
      if (!BuildRequest(chunkItems.data(), chunkItems.size(), defaultDtb,
                        &request)) {
        MarkTransportFailure();
        return false;
      }
      std::vector<std::uint8_t> response;
      if (!ExecuteChainRequest(lc, request, &response)) {
        MarkTransportFailure();
        return false;
      }
      if (response.empty() ||
          !ParseResponse(response.data(), response.size(),
                         chunkItems.data(), chunkItems.size(),
                         chunkResults.data())) {
        MarkTransportFailure();
        return false;
      }
    }

    for (std::size_t local = 0u; local < chunkCount; ++local) {
      results[chunkOriginal[local]] = chunkResults[local];
    }
  }
  return true;
}

bool ReadPhysical(std::uint64_t physical_address, void* buffer,
                  std::size_t size) {
  if (!DirectVmExitConfigured() || !buffer || size == 0u ||
      size > (std::numeric_limits<std::size_t>::max)() ||
      physical_address >
          (std::numeric_limits<std::uint64_t>::max)() -
              static_cast<std::uint64_t>(size - 1u)) {
    return false;
  }
  std::memset(buffer, 0, size);
  constexpr std::uint64_t kDirectReadBudget =
      atk_chain::VmExitChainDataBudget(1u);
  auto* destination = static_cast<std::uint8_t*>(buffer);
  std::size_t offset = 0u;
  g_physicalRequests.fetch_add(1u, std::memory_order_relaxed);
  while (offset < size) {
    const std::size_t chunk = (std::min)(
        size - offset, static_cast<std::size_t>(kDirectReadBudget));
    Item item{};
    item.baseAddress = physical_address + static_cast<std::uint64_t>(offset);
    item.flags = kFlagPhysical;
    item.hopCount = 0u;
    item.finalLength = static_cast<std::uint32_t>(chunk);
    item.outputBuffer = destination + offset;
    Result result{};
    if (!ReadBatch(&item, 1u, &result) ||
        result.status != kStatusOk || result.bytesRead != chunk) {
      g_physicalFailures.fetch_add(1u, std::memory_order_relaxed);
      return false;
    }
    offset += chunk;
  }
  g_physicalSuccesses.fetch_add(1u, std::memory_order_relaxed);
  return true;
}

bool ReadVirtual(std::uint64_t virtual_address, void* buffer,
                 std::size_t size) {
  if (!DirectVmExitConfigured() || !buffer || size == 0u ||
      virtual_address >
          (std::numeric_limits<std::uint64_t>::max)() -
              static_cast<std::uint64_t>(size - 1u)) {
    return false;
  }
  std::memset(buffer, 0, size);
  constexpr std::uint64_t kDirectReadBudget =
      atk_chain::VmExitChainDataBudget(1u);
  auto* destination = static_cast<std::uint8_t*>(buffer);
  std::size_t offset = 0u;
  while (offset < size) {
    const std::size_t chunk = (std::min)(
        size - offset, static_cast<std::size_t>(kDirectReadBudget));
    Item item{};
    item.baseAddress = virtual_address + static_cast<std::uint64_t>(offset);
    item.flags = kFlagVirtual;
    item.hopCount = 0u;
    item.finalLength = static_cast<std::uint32_t>(chunk);
    item.outputBuffer = destination + offset;
    Result result{};
    if (!ReadBatch(&item, 1u, &result) ||
        result.status != kStatusOk || result.bytesRead != chunk) {
      return false;
    }
    offset += chunk;
  }
  return true;
}

bool ReadVirtualForPid(std::uint32_t pid, std::uint64_t virtual_address,
                       void* buffer, std::size_t size) {
  if (!DirectVmExitConfigured() || !buffer || size == 0u || pid == 0u ||
      virtual_address >
          (std::numeric_limits<std::uint64_t>::max)() -
              static_cast<std::uint64_t>(size - 1u)) {
    return false;
  }
  const VMM_HANDLE vmm = DmaData::vHandle;
  if (!vmm) return false;
  RuntimeState& state = State();
  std::uint64_t dtb = 0;
  {
    std::lock_guard<std::mutex> lock(state.mutex);
    dtb = CachedDtbLocked(state, vmm, static_cast<DWORD>(pid));
  }
  if (!dtb) return false;
  std::memset(buffer, 0, size);
  constexpr std::uint64_t kDirectReadBudget =
      atk_chain::VmExitChainDataBudget(1u);
  auto* destination = static_cast<std::uint8_t*>(buffer);
  std::size_t offset = 0u;
  while (offset < size) {
    const std::size_t chunk = (std::min)(
        size - offset, static_cast<std::size_t>(kDirectReadBudget));
    Item item{};
    item.dtb = dtb;
    item.baseAddress = virtual_address + static_cast<std::uint64_t>(offset);
    item.flags = kFlagVirtual;
    item.hopCount = 0u;
    item.finalLength = static_cast<std::uint32_t>(chunk);
    item.outputBuffer = destination + offset;
    Result result{};
    if (!ReadBatch(&item, 1u, &result) ||
        result.status != kStatusOk || result.bytesRead != chunk) {
      return false;
    }
    offset += chunk;
  }
  return true;
}

bool TranslateVirtual(std::uint64_t virtual_address,
                      std::uint64_t* physical_address) {
  if (!DirectVmExitConfigured() || !physical_address ||
      virtual_address > 0x7FFFFFFFFFFFULL) {
    return false;
  }
  const std::uint64_t dtb = CurrentDtb();
  if (!dtb) return false;
  constexpr std::uint64_t kPageMask = 0x000FFFFFFFFFF000ULL;
  constexpr std::uint64_t kLargePage2mMask = 0x000FFFFFFFE00000ULL;
  constexpr std::uint64_t kLargePage1gMask = 0x000FFFFFC0000000ULL;
  const auto read_entry = [](std::uint64_t address, std::uint64_t* value) {
    return ReadPhysical(address, value, sizeof(*value));
  };
  std::uint64_t entry = 0u;
  if (!read_entry((dtb & kPageMask) +
                      (((virtual_address >> 39u) & 0x1FFULL) * 8ULL),
                  &entry) ||
      (entry & 1u) == 0u) {
    return false;
  }
  if (!read_entry((entry & kPageMask) +
                      (((virtual_address >> 30u) & 0x1FFULL) * 8ULL),
                  &entry) ||
      (entry & 1u) == 0u) {
    return false;
  }
  if ((entry & (1ULL << 7u)) != 0u) {
    *physical_address = (entry & kLargePage1gMask) +
                        (virtual_address & 0x3FFFFFFFULL);
    return true;
  }
  if (!read_entry((entry & kPageMask) +
                      (((virtual_address >> 21u) & 0x1FFULL) * 8ULL),
                  &entry) ||
      (entry & 1u) == 0u) {
    return false;
  }
  if ((entry & (1ULL << 7u)) != 0u) {
    *physical_address = (entry & kLargePage2mMask) +
                        (virtual_address & 0x1FFFFFULL);
    return true;
  }
  if (!read_entry((entry & kPageMask) +
                      (((virtual_address >> 12u) & 0x1FFULL) * 8ULL),
                  &entry) ||
      (entry & 1u) == 0u) {
    return false;
  }
  *physical_address = (entry & kPageMask) + (virtual_address & 0xFFFULL);
  return true;
}

DirectStats GetDirectStats() {
  DirectStats stats;
  stats.chain_requests = g_chainRequests.load(std::memory_order_relaxed);
  stats.chain_successes = g_chainSuccesses.load(std::memory_order_relaxed);
  stats.chain_failures = g_chainFailures.load(std::memory_order_relaxed);
  stats.chain_items = g_chainItems.load(std::memory_order_relaxed);
  stats.chain_bytes = g_chainBytes.load(std::memory_order_relaxed);
  stats.physical_requests = g_physicalRequests.load(std::memory_order_relaxed);
  stats.physical_successes =
      g_physicalSuccesses.load(std::memory_order_relaxed);
  stats.physical_failures =
      g_physicalFailures.load(std::memory_order_relaxed);
  stats.dtb_queries = g_dtbQueries.load(std::memory_order_relaxed);
  return stats;
}

void ResetDirectStats() {
  g_chainRequests.store(0u, std::memory_order_relaxed);
  g_chainSuccesses.store(0u, std::memory_order_relaxed);
  g_chainFailures.store(0u, std::memory_order_relaxed);
  g_chainItems.store(0u, std::memory_order_relaxed);
  g_chainBytes.store(0u, std::memory_order_relaxed);
  g_physicalRequests.store(0u, std::memory_order_relaxed);
  g_physicalSuccesses.store(0u, std::memory_order_relaxed);
  g_physicalFailures.store(0u, std::memory_order_relaxed);
  g_dtbQueries.store(0u, std::memory_order_relaxed);
}

bool ReadBatchCoalesced(Item* items, std::size_t count, Result* results) {
  if (!items || !results) return false;
  if (count == 0u) return true;
  for (std::size_t i = 0u; i < count; ++i) results[i] = Result{};
  if (count > kMaxItems) return ReadBatch(items, count, results);
  if (UseDirectVmExit()) return ReadBatch(items, count, results);

  std::uint64_t totalBytes = 0u;
  for (std::size_t i = 0u; i < count; ++i) {
    const Item& item = items[i];
    if (!IsValidItem(item)) return ReadBatch(items, count, results);
    if (HasParent(item)) {
      if (static_cast<std::size_t>(item.parentIndex) >= i) {
        return ReadBatch(items, count, results);
      }
    } else if (item.parentIndex != 0) {
      return ReadBatch(items, count, results);
    }
    totalBytes += item.finalLength;
    if (totalBytes > kMaxTotalBytes) {
      return ReadBatch(items, count, results);
    }
  }

  HANDLE lc = nullptr;
  std::uint64_t defaultDtb = 0u;
  if (!SnapshotRuntime(&lc, &defaultDtb) || !lc) return false;

  auto job = std::make_shared<CoalescedJob>();
  job->items.assign(items, items + count);
  job->results.assign(count, Result{});
  job->lc = lc;
  job->defaultDtb = defaultDtb;
  job->runtimeGeneration = g_runtimeGeneration.load(std::memory_order_acquire);
  job->totalBytes = totalBytes;

  CoalescedQueue& queue = Queue();
  bool leader = false;
  {
    std::lock_guard<std::mutex> lock(queue.mutex);
    queue.pending.push_back(job);
    // When older jobs are already waiting for a handoff, only the queue front
    // may become the next leader; a fresh caller must never overtake them and
    // risk returning before its own job has been dispatched.
    if (!queue.leaderActive && queue.pending.size() == 1u) {
      queue.leaderActive = true;
      leader = true;
    }
  }

  if (!leader) {
    std::unique_lock<std::mutex> lock(queue.mutex);
    queue.cv.wait(lock, [&]() {
      return job->done ||
             (!queue.leaderActive && !queue.pending.empty() &&
              queue.pending.front() == job);
    });
    if (!job->done) {
      queue.leaderActive = true;
      leader = true;
    }
  }

  if (leader) GatherCoalescedPeers(queue);

  while (leader && !job->done) {
    std::vector<std::shared_ptr<CoalescedJob>> batch;
    std::size_t totalItems = 0u;
    std::uint64_t groupBytes = 0u;
    {
      std::lock_guard<std::mutex> lock(queue.mutex);
      while (!queue.pending.empty()) {
        const auto& next = queue.pending.front();
        if (!batch.empty() &&
            !CanMergeCoalescedJob(*batch.front(), *next, totalItems,
                                  groupBytes)) {
          break;
        }
        batch.push_back(next);
        queue.pending.pop_front();
        totalItems += next->items.size();
        groupBytes += next->totalBytes;
      }
    }

    bool transportOk = false;
    try {
      transportOk = ExecuteCoalescedGroup(batch);
    } catch (...) {
      // Never leave queued callers waiting on a dead leader after an
      // allocation/protocol helper throws.
      transportOk = false;
    }
    {
      std::lock_guard<std::mutex> lock(queue.mutex);
      for (const auto& completed : batch) {
        completed->transportOk = transportOk;
        completed->done = true;
      }
      queue.leaderActive = false;
      queue.cv.notify_all();
    }
    leader = false;
  }

  for (std::size_t i = 0u; i < count; ++i) results[i] = job->results[i];
  return job->transportOk;
}

bool Read(Item& item, Result* result) {
  Result local{};
  if (!ReadBatch(&item, 1u, &local)) return false;
  if (result) *result = local;
  return true;
}

}  // namespace atk_chain
