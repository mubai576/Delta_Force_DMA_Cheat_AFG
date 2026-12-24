#pragma once
// ACE shadow YMM15_hi key acquisition via driver-side thread snapshots
// (ported from 解密1203). Validates each candidate key against
// ShadowContext::VerifyYmm15Mac before publishing it.
#include "Coord1203/coord_shadow.hpp"
#include "Coord1203/thread_discovery.hpp"
#include "../Memory/coordlab_protocol.h"

#include <Windows.h>
#include <array>
#include <cstdint>
#include <cstring>

namespace game_coordinates {

struct DriverSnapshotProbeSummary {
    std::uint32_t threads_total = 0;
    std::uint32_t ioctl_ok = 0;
    std::uint32_t records_seen = 0;
    std::uint32_t retry_count = 0;
    std::uint32_t not_found_count = 0;
    std::uint32_t empty_count = 0;
    DWORD matched_tid = 0;
    const char* matched_source = "";
    DWORD last_win32_err = 0;
    std::int32_t last_status = 0;
    bool generation_changed = false;
};

// Driver-side XState probe (CL_IOCTL_THREAD_SNAPSHOT): reads ACE anchor thread
// XState via the SJZCoordLab driver. Ported from 解密1203's
// ProbeDriverThreadSnapshots.
// query(tid, thread_handle_or_null, snapshot, &win32_err) -> bool
template <class SnapshotQuery>
inline DriverSnapshotProbeSummary ProbeDriverThreadSnapshots(
    DWORD pid, const dfcoord::Reader& reader, std::uint64_t base,
    coord_shadow::ShadowContext& shadow, SnapshotQuery&& query) {
    DriverSnapshotProbeSummary sum{};
    auto discovery = dfcoord::threads::Discover(pid, shadow.anchor_handle, 0);
    const auto check_tid = [&](const dfcoord::threads::Candidate& thread) -> bool {
        ++sum.threads_total;
        CL_THREAD_SNAPSHOT snap{};
        DWORD err = 0;
        const int max_retries = (thread.sources & dfcoord::threads::Anchor) ? 8 : 4;
        for (int attempt = 0; attempt < max_retries; ++attempt) {
            if (!shadow.IsCurrent(reader, base)) {
                sum.generation_changed = true;
                shadow.ClearKey();
                return false;
            }
            HANDLE th = thread.handle ? thread.handle.Get() : nullptr;
            const bool ok = query(thread.tid, th, snap, &err);
            if (!ok) {
                sum.last_win32_err = err;
                return false;
            }
            ++sum.ioctl_ok;
            sum.last_status = snap.Status;
            if (snap.Status == CL_STATUS_RETRY) {
                ++sum.retry_count;
                continue;
            }
            if (snap.Status == CL_STATUS_NOT_FOUND) ++sum.not_found_count;
            if (snap.Status == CL_STATUS_SUCCESS && snap.Count == 0) ++sum.empty_count;
            if (snap.Status != CL_STATUS_SUCCESS || snap.Count == 0) return false;
            for (std::uint32_t i = 0; i < snap.Count; ++i) {
                const auto& rec = snap.Records[i];
                if (!rec.Valid || !(rec.XStateMask & 4ULL) || !(rec.ContextMask & 4ULL))
                    continue;
                ++sum.records_seen;
                std::array<std::uint8_t, 16> candidate{};
                std::memcpy(candidate.data(), rec.Ymm15Hi, sizeof(candidate));
                if (shadow.VerifyYmm15Mac(candidate)) {
                    if (!shadow.IsCurrent(reader, base)) {
                        sum.generation_changed = true;
                        shadow.ClearKey();
                        return false;
                    }
                    sum.matched_tid = thread.tid;
                    sum.matched_source = dfcoord::threads::SourceName(thread.sources);
                    shadow.SetKey(candidate, "driver-xstate");
                    return true;
                }
            }
            return false;
        }
        return false;
    };
    for (const auto& thread : discovery.candidates) {
        if (check_tid(thread) || sum.generation_changed) break;
    }
    return sum;
}

}  // namespace game_coordinates
