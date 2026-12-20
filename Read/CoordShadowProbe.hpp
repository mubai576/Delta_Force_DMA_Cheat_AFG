#pragma once
// ACE XState probe for YMM15_hi key acquisition (ported from 解密1203).
// Uses user-mode GetThreadContext(CONTEXT_XSTATE + AVX) and validates the
// candidate key against ShadowContext::VerifyYmm15Mac before publishing it.
#include "Coord1203/coord_shadow.hpp"
#include "Coord1203/thread_discovery.hpp"
#include "../Memory/coordlab_protocol.h"

#include <Windows.h>
#include <array>
#include <cstdint>
#include <cstring>
#include <memory>

namespace game_coordinates {

struct XStateProbeSummary {
    std::uint32_t threads_total = 0;
    std::uint32_t open_ok = 0;
    std::uint32_t ctx_ok = 0;
    DWORD matched_tid = 0;
    DWORD last_err = 0;
    bool api_ok = false;
};

inline XStateProbeSummary ProbeProcessThreadsXStateYmm15(
    DWORD pid, coord_shadow::ShadowContext& shadow) {
    XStateProbeSummary sum{};
    const HMODULE k32 = GetModuleHandleW(L"kernel32.dll");
    using InitCtxFn = BOOL(WINAPI*)(PVOID, DWORD, PCONTEXT*, PDWORD);
    using SetMaskFn = BOOL(WINAPI*)(PCONTEXT, DWORD64);
    using GetMaskFn = BOOL(WINAPI*)(PCONTEXT, PDWORD64);
    using LocFeatFn = PVOID(WINAPI*)(PCONTEXT, DWORD, PDWORD);
    const auto init_ctx = reinterpret_cast<InitCtxFn>(
        k32 ? GetProcAddress(k32, "InitializeContext") : nullptr);
    const auto set_mask = reinterpret_cast<SetMaskFn>(
        k32 ? GetProcAddress(k32, "SetXStateFeaturesMask") : nullptr);
    const auto get_mask = reinterpret_cast<GetMaskFn>(
        k32 ? GetProcAddress(k32, "GetXStateFeaturesMask") : nullptr);
    const auto loc_feat = reinterpret_cast<LocFeatFn>(
        k32 ? GetProcAddress(k32, "LocateXStateFeature") : nullptr);
    if (!init_ctx || !set_mask || !get_mask || !loc_feat) {
        sum.last_err = ERROR_PROC_NOT_FOUND;
        return sum;
    }

    constexpr DWORD kContextXState = 0x100040u;  // CONTEXT_AMD64 | CONTEXT_XSTATE
    constexpr DWORD64 kMaskAvx = 4ULL;           // XSTATE_MASK_AVX
    DWORD ctx_len = 0;
    PCONTEXT ctx = nullptr;
    init_ctx(nullptr, kContextXState, &ctx, &ctx_len);
    if (ctx_len == 0 || ctx_len > 16384u) {
        sum.last_err = GetLastError();
        return sum;
    }
    struct alignas(64) AlignedBuf {
        std::uint8_t bytes[16384];
    };
    auto buf = std::make_unique<AlignedBuf>();
    sum.api_ok = true;

    const auto discovery = dfcoord::threads::Discover(pid, shadow.anchor_handle);
    for (const auto& thread : discovery.candidates) {
        ++sum.threads_total;
        const HANDLE th = thread.handle
                              ? thread.handle.Get()
                              : OpenThread(THREAD_GET_CONTEXT, FALSE, thread.tid);
        if (!th) {
            sum.last_err = GetLastError();
            continue;
        }
        const auto close_thread = [&] {
            if (!thread.handle)
                CloseHandle(th);
        };
        ++sum.open_ok;
        std::memset(buf->bytes, 0, ctx_len);
        DWORD len = ctx_len;
        ctx = nullptr;
        if (!init_ctx(buf->bytes, kContextXState, &ctx, &len) ||
            !set_mask(ctx, kMaskAvx)) {
            sum.last_err = GetLastError();
            close_thread();
            continue;
        }
        if (!GetThreadContext(th, ctx)) {
            sum.last_err = GetLastError();
            close_thread();
            continue;
        }
        close_thread();
        ++sum.ctx_ok;
        DWORD64 mask = 0;
        if (!get_mask(ctx, &mask) || (mask & kMaskAvx) == 0)
            continue;
        DWORD avx_len = 0;
        const auto* avx =
            static_cast<const std::uint8_t*>(loc_feat(ctx, 2, &avx_len));
        if (!avx || avx_len < 0x100u)
            continue;
        std::array<std::uint8_t, 16> candidate{};
        std::memcpy(candidate.data(), avx + 0xF0u, 16);
        if (shadow.VerifyYmm15Mac(candidate)) {
            sum.matched_tid = thread.tid;
            shadow.SetKey(candidate, "xstate");
            break;
        }
    }
    return sum;
}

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

// Driver-side XState probe (CL_IOCTL_THREAD_SNAPSHOT): used as fallback when
// user-mode GetThreadContext cannot read the ACE anchor thread. Ported from
// 解密1203's ProbeDriverThreadSnapshots.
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
