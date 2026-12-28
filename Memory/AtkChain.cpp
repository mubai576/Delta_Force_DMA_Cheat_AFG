#include "AtkChain.h"
#include "Mem.h"

#include <Windows.h>

#include <cstdlib>
#include <cstring>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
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
};

std::atomic<std::uint64_t> g_runtimeGeneration{ 1u };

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

std::uint64_t QueryProcessDtb(VMM_HANDLE vmm, DWORD pid) {
  if (!vmm || !pid) return 0;
  VMMDLL_PROCESS_INFORMATION info{};
  info.magic = VMMDLL_PROCESS_INFORMATION_MAGIC;
  info.wVersion = VMMDLL_PROCESS_INFORMATION_VERSION;
  SIZE_T size = sizeof(info);
  if (!VMMDLL_ProcessGetInformation(vmm, pid, &info, &size)) return 0;
  return info.paDTB;
}

// Must be called with state.mutex held. Refreshes the LeechCore handle and
// DTB when the VMM handle / PID changed or the cached DTB is stale.
bool RefreshLocked(RuntimeState& state, VMM_HANDLE vmm, DWORD pid,
                   HANDLE* outLc, std::uint64_t* outDtb) {
  if (!vmm || !pid) return false;
  if (state.vmm != vmm || state.pid != pid) {
    state.vmm = vmm;
    state.pid = pid;
    state.lc = nullptr;
    state.dtb = 0;
    state.dtbStamp = 0;
    state.backoffUntil = 0;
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

void MarkTransportFailure() {
  RuntimeState& state = State();
  std::lock_guard<std::mutex> lock(state.mutex);
  state.backoffUntil = GetTickCount64() + 2000ULL;
}

struct Component {
  std::vector<std::size_t> indices;  // ascending original indices
  std::size_t totalBytes = 0u;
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

void Reset() {
  RuntimeState& state = State();
  std::lock_guard<std::mutex> lock(state.mutex);
  state.vmm = nullptr;
  state.pid = 0;
  state.lc = nullptr;
  state.dtb = 0;
  state.dtbStamp = 0;
  state.backoffUntil = 0;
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

  HANDLE lc = nullptr;
  std::uint64_t defaultDtb = 0;
  if (!SnapshotRuntime(&lc, &defaultDtb) || !lc) return false;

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
  }

  std::vector<std::size_t> originalToLocal(count, count);
  std::vector<Item> chunkItems;
  std::vector<Result> chunkResults;
  std::vector<std::uint8_t> request;

  std::size_t componentPos = 0u;
  while (componentPos < components.size()) {
    std::size_t chunkCount = 0u;
    std::uint64_t chunkBytes = 0u;
    std::vector<std::size_t> chunkOriginal;
    while (componentPos < components.size()) {
      const Component& comp = components[componentPos];
      if (comp.indices.size() > kMaxItems ||
          comp.totalBytes > kMaxTotalBytes) {
        MarkTransportFailure();
        return false;
      }
      if (chunkCount != 0u &&
          (chunkCount + comp.indices.size() > kMaxItems ||
           chunkBytes + comp.totalBytes > kMaxTotalBytes)) {
        break;
      }
      for (const std::size_t index : comp.indices) {
        originalToLocal[index] = chunkOriginal.size();
        chunkOriginal.push_back(index);
      }
      chunkCount += comp.indices.size();
      chunkBytes += comp.totalBytes;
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
    if (!BuildRequest(chunkItems.data(), chunkItems.size(), defaultDtb,
                      &request)) {
      MarkTransportFailure();
      return false;
    }

    PBYTE outBuf = nullptr;
    DWORD outBytes = 0u;
    BOOL ok = FALSE;
    {
      std::lock_guard<std::mutex> commandLock(CommandLock());
      mem::NoteBatchRead(chunkItems.size(), chunkBytes);
      ok = LcCommand(
          lc, kLcCommandReadChain, static_cast<DWORD>(request.size()),
          request.data(), &outBuf, &outBytes);
    }
    if (!ok) {
      if (outBuf) LcMemFree(outBuf);
      MarkTransportFailure();
      return false;
    }
    chunkResults.assign(chunkCount, Result{});
    bool parsed = false;
    if (outBuf && outBytes != 0u) {
      parsed = ParseResponse(outBuf, static_cast<std::size_t>(outBytes),
                             chunkItems.data(), chunkItems.size(),
                             chunkResults.data());
    }
    if (outBuf) LcMemFree(outBuf);
    if (!parsed) {
      MarkTransportFailure();
      return false;
    }

    for (std::size_t local = 0u; local < chunkCount; ++local) {
      results[chunkOriginal[local]] = chunkResults[local];
    }
  }
  return true;
}

bool ReadBatchCoalesced(Item* items, std::size_t count, Result* results) {
  if (!items || !results) return false;
  if (count == 0u) return true;
  for (std::size_t i = 0u; i < count; ++i) results[i] = Result{};
  if (count > kMaxItems) return ReadBatch(items, count, results);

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
