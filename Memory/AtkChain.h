#pragma once
// ATK declarative batch chained memory read runtime wrapper.
//
// Local/QUIC/L2 modes reuse the LeechCore handle owned by VMM
// (VMMDLL_OPT_CORE_LEECHCORE_HANDLE) and issue ATK_LC_CMD_READ_CHAIN through
// LcCommand. VMCALL mode instead calls ATK.dll's ATKReadChainBatch on the
// ATKConnectVmExit client. Virtual chains use the active process DTB from VMM.

#include "AtkChainWire.h"

#include <cstddef>
#include <cstdint>
#include <mutex>

// ATK 链式批量读取运行层：普通模式复用当前 VMM 的 LeechCore 连接，VMCALL 模式
// 调用 ATKConnectVmExit 客户端导出；多个父/子指针链按驱动限制拆批并汇总结果。
namespace atk_chain {

struct DirectStats {
  std::uint64_t chain_requests = 0;
  std::uint64_t chain_successes = 0;
  std::uint64_t chain_failures = 0;
  std::uint64_t chain_items = 0;
  std::uint64_t chain_bytes = 0;
  std::uint64_t physical_requests = 0;
  std::uint64_t physical_successes = 0;
  std::uint64_t physical_failures = 0;
  std::uint64_t dtb_queries = 0;
};

// Process-wide serialization for ATK LcCommand calls issued by the client
// (chain reads and remote XState probes). Serializing avoids saturating the
// backend's finite QUIC substream pool when decode contexts issue I/O.
std::mutex& CommandLock();

// True when the active backend is ATK, the process DTB is available and the
// chain path is not disabled by AFG_ATK_CHAIN=0 (legacy AFG_ATKF1_CHAIN).
bool Available();

// True only when the active ATK device is configured for direct VMCALL/VMEXIT.
bool DirectVmExitEnabled();

// Drops cached LeechCore handle / DTB state (safe to call at any time).
void Reset();

// Active process DTB, or 0 when unavailable.
std::uint64_t CurrentDtb();

// Executes a batch of chain items. Root items with dtb == 0 use CurrentDtb();
// child items with dtb == 0 inherit the parent's effective DTB. Request
// splitting keeps each parent/child tree in the same LcCommand batch and
// respects the driver's 256-item / 3 MiB limits.
// Returns false on transport/protocol failure; per-item failures are reported
// through results[i].status when true is returned.
bool ReadBatch(Item* items, std::size_t count, Result* results);

// Direct VMEXIT convenience readers. These never fall back to VMM/ATKd.
bool ReadPhysical(std::uint64_t physical_address, void* buffer,
                  std::size_t size);
bool ReadVirtual(std::uint64_t virtual_address, void* buffer,
                 std::size_t size);
bool ReadVirtualForPid(std::uint32_t pid, std::uint64_t virtual_address,
                       void* buffer, std::size_t size);
bool TranslateVirtual(std::uint64_t virtual_address,
                      std::uint64_t* physical_address);

DirectStats GetDirectStats();
void ResetDirectStats();

// Coalesces concurrently submitted scattered-chain batches into shared
// READ_CHAIN commands. Decode contexts keep their independent buffers and
// results; only the backend submission is merged. Callers outside a
// CoalesceScope are dispatched without an artificial wait window.
bool ReadBatchCoalesced(Item* items, std::size_t count, Result* results);

// Marks the calling thread as one of a known group of concurrent callers.
// Within the scope, ReadBatchCoalesced gathers compatible peer batches for up
// to gatherWindowMicros (or until expectedCallers arrive) before submission.
// The previous thread-local hint is restored on destruction.
class CoalesceScope {
 public:
  CoalesceScope(std::size_t expectedCallers,
                std::uint32_t gatherWindowMicros);
  ~CoalesceScope();

  CoalesceScope(const CoalesceScope&) = delete;
  CoalesceScope& operator=(const CoalesceScope&) = delete;

 private:
  std::size_t previousExpectedCallers_;
  std::uint32_t previousGatherWindowMicros_;
};

// Convenience single-item wrapper.
bool Read(Item& item, Result* result);

}  // namespace atk_chain
