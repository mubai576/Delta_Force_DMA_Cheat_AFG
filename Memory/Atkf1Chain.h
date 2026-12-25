#pragma once
// ATKF1 declarative batch chained memory read runtime wrapper.
//
// Uses the LeechCore handle already owned by VMM (VMMDLL_OPT_CORE_LEECHCORE_HANDLE)
// and issues ATKF1_LC_CMD_READ_CHAIN through LcCommand, so no second ATKF1
// connection is created and the existing VMM/ATKF1 device session is reused.
// Virtual chains use the active process DTB queried from VMM.

#include "Atkf1ChainWire.h"

#include <mutex>

namespace atkf1_chain {

// Process-wide serialization for ATKF1 LcCommand calls issued by the client
// (chain reads and remote XState probes). Serializing avoids saturating the
// backend's finite QUIC substream pool when coordinate workers run in parallel.
std::mutex& CommandLock();

// True when the active backend is ATKF1, the process DTB is available and the
// chain path is not disabled by AFG_ATKF1_CHAIN=0.
bool Available();

// Drops cached LeechCore handle / DTB state (safe to call at any time).
void Reset();

// Active process DTB, or 0 when unavailable.
std::uint64_t CurrentDtb();

// Executes a batch of chain items. Items with dtb == 0 use CurrentDtb().
// Large batches are split to the driver's 256-item / 3 MiB limits.
// Returns false on transport/protocol failure; per-item failures are reported
// through results[i].status when true is returned.
bool ReadBatch(Item* items, std::size_t count, Result* results);

// Convenience single-item wrapper.
bool Read(Item& item, Result* result);

}  // namespace atkf1_chain
