#pragma once
// ATK declarative batch chained memory read runtime wrapper.
//
// Uses the LeechCore handle already owned by VMM (VMMDLL_OPT_CORE_LEECHCORE_HANDLE)
// and issues ATK_LC_CMD_READ_CHAIN through LcCommand, so no second ATK
// connection is created and the existing VMM/ATK device session is reused.
// Virtual chains use the active process DTB queried from VMM.

#include "AtkChainWire.h"

#include <mutex>

// ATK 链式批量读取运行层：复用当前 VMM 的 LeechCore 连接，串行发送链式命令，
// 将多个父/子指针链按驱动限制拆批并汇总逐项结果。
namespace atk_chain {

// Process-wide serialization for ATK LcCommand calls issued by the client
// (chain reads and remote XState probes). Serializing avoids saturating the
// backend's finite QUIC substream pool when decode contexts issue I/O.
std::mutex& CommandLock();

// True when the active backend is ATK, the process DTB is available and the
// chain path is not disabled by AFG_ATK_CHAIN=0 (legacy AFG_ATKF1_CHAIN).
bool Available();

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
