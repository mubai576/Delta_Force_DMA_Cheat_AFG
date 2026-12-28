#pragma once
// ATK generic thread-context probe runtime wrapper.
//
// Uses the public ATK SDK (ATKQueryThreadContext) through the already-loaded
// ATK.dll. Supports the generic modes exposed by ATK:
//   * RUNNING_ONLY DPC snapshot (mode 3)
//   * full-process paginated scan (mode 1, Cursor/NextCursor + RespFlags)
//   * specified TID group / single TID (modes 2/4, available for callers)
//
// Raw per-thread entries are returned by ATK. AFG filters to unique non-zero
// YMM15_hi candidates; callers must MAC-verify every candidate with
// ShadowContext::VerifyYmm15Mac before SetKey().
#include "AtkThreadXStateWire.h"

#include <cstdint>
#include <vector>

// ATK 线程上下文与统一捕获运行层：动态调用已加载 ATK.dll 的探针接口，
// 返回原始候选快照或捕获事件，密钥和业务坐标校验由上层完成。
namespace atk_xstate {

struct ProbeSummary {
  bool request_ok = false;
  std::uint32_t candidate_count = 0;
  std::int32_t win32_error = 0;
  std::uint32_t transport_error = 0;
  std::uint32_t wire_status = 0;
  std::int32_t kernel_ntstatus = 0;
  std::uint32_t pages = 0;
  std::uint32_t threads_returned = 0;
  std::uint32_t threads_scanned = 0;
  bool truncated = false;
  bool running_only = false;
  bool ept_probe = false;
};

// True when the active backend is ATK, the probe is not disabled by
// AFG_ATK_REMOTE_XSTATE=0 (legacy AFG_ATKF1_REMOTE_XSTATE), the device spec is
// pipe/QUIC (L2 has no thread-context path) and ATK.dll exports are available.
bool Available();

// Route A: install a short-lived pure-observation EPT probe at target_va
// (requires VT enabled and ATK_PERM_HOOK), poll the driver's lock-free probe
// cache for up to wait_ms, and always remove the probe before returning.
// Returns false when the probe APIs are unavailable/install fails; callers
// should then fall back to ProbeRunningOnly/ProbeFullScan.
bool ProbeEpt(std::uint32_t process_id, std::uint64_t target_va,
              std::uint32_t wait_ms, std::uint32_t max_threads,
              std::vector<Candidate>* candidates,
              ProbeSummary* summary = nullptr);

// Mode 3: asks the driver to snapshot currently-running target threads.
bool ProbeRunningOnly(std::uint32_t process_id, std::uint32_t max_threads,
                      std::vector<Candidate>* candidates,
                      ProbeSummary* summary = nullptr);

// Mode 1: walks every target thread using Cursor/NextCursor pagination.
bool ProbeFullScan(std::uint32_t process_id, std::uint32_t max_threads,
                   std::vector<Candidate>* candidates,
                   ProbeSummary* summary = nullptr);

// Unified Capture ABI wrapper (Phase 1 PROBE_SINGLE / PROBE_PAIR). Uses the
// same cached ATK.dll client as the thread-context probes. L2 mode does not
// support capture and returns false. Callers supply full SDK request structs.
struct CaptureStatus {
  bool request_ok = false;
  std::int32_t win32_error = 0;
  std::uint32_t transport_error = 0;
  std::uint32_t wire_status = 0;
  std::int32_t kernel_ntstatus = 0;
};

// True when the unified capture exports exist and the active ATK spec supports
// capture (local pipe or QUIC; not L2) and the probe env switch is enabled.
bool CaptureAvailable();

bool CaptureInstall(const WireCaptureInstallParams& params,
                    std::uint64_t* out_capture_id,
                    CaptureStatus* status = nullptr);

bool CaptureRemove(std::uint64_t capture_id,
                   CaptureStatus* status = nullptr);

bool CaptureClear(std::uint64_t capture_id,
                  CaptureStatus* status = nullptr);

// Polls the ring buffer. out_buffer receives only the event stream payload;
// out_info is filled by the SDK. On success returns true and status->request_ok
// is set; empty polls are still successes.
bool CapturePoll(const WireCapturePollParams& params,
                 void* out_buffer,
                 std::uint32_t buffer_bytes,
                 WireCapturePollInfo* out_info,
                 CaptureStatus* status = nullptr);

// Compatibility helper: tries RUNNING_ONLY first and falls back to the full
// paginated scan when RUNNING_ONLY returns no usable candidates or fails.
// anchor_handle is retained for API compatibility and is not required by the
// generic thread-context interface.
bool Probe(std::uint32_t process_id, std::uint64_t anchor_handle,
           std::uint32_t max_candidates, std::vector<Candidate>* candidates,
           ProbeSummary* summary = nullptr);

}  // namespace atk_xstate
