#pragma once
// ATK generic thread-context SDK ABI subset and pure helpers.
//
// Mirrors the public ATK SDK surface in
//   D:\Project\driver\ATKF1\shared\include\ATK_api.h
//   D:\Project\driver\ATKF1\shared\include\ATK_abi.h
//
// AFG dynamically resolves ATKConnect / ATKConnectQuic / ATKDisconnect /
// ATKQueryThreadContext from the already-loaded ATK.dll (loaded by
// AtkBackend::LoadRuntime). This avoids a second LeechCore-specific command
// bridge while still sharing the local pipe / trusted QUIC client identity.
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

// ATK 线程上下文与统一捕获的 ABI 镜像及纯辅助函数；线格式版本由驱动和 SDK 共同约束。
namespace atk_xstate {

inline constexpr std::uint32_t kPermRead = 1u;
inline constexpr std::uint32_t kPermWrite = 1u << 1;
inline constexpr std::uint32_t kPermHook = 1u << 2;
inline constexpr std::uint32_t kAtkTrOk = 0u;
inline constexpr std::uint32_t kAtkWstatusOk = 0u;
inline constexpr std::uint16_t kDefaultQuicPort = 8443u;

inline constexpr std::uint32_t kMaskGpr = 1u << 0;
inline constexpr std::uint32_t kMaskXmm = 1u << 1;
inline constexpr std::uint32_t kMaskYmm = 1u << 2;
inline constexpr std::uint32_t kMaskDr = 1u << 3;
inline constexpr std::uint32_t kMaskSeg = 1u << 4;
inline constexpr std::uint32_t kMaskAll =
    kMaskGpr | kMaskXmm | kMaskYmm | kMaskDr | kMaskSeg;

inline constexpr std::uint32_t kMaxThreadsPerPage = 32u;
inline constexpr std::uint32_t kFlagRunningOnly = 1u << 0;
inline constexpr std::uint32_t kFlagProbeCache = 1u << 1;
inline constexpr std::uint32_t kKnownFlags =
    kFlagRunningOnly | kFlagProbeCache;
inline constexpr std::uint32_t kRespFlagMore = 1u << 0;
inline constexpr std::uint32_t kRespFlagTruncated = 1u << 1;
inline constexpr std::uint32_t kSourceKernelSave = 1u;
inline constexpr std::uint32_t kSourceVmxRoot = 2u;
inline constexpr std::uint32_t kSourceEptProbe = 3u;

// Unified Capture ABI (ATK_OP_CAPTURE_CTRL / ATK_OP_CAPTURE_POLL).
inline constexpr std::uint32_t kCapMaxSlots = 4u;
inline constexpr std::uint32_t kCapMaxExitAddrs = 8u;
inline constexpr std::uint32_t kCapMaxEventDataBytes = 4096u;
inline constexpr std::uint32_t kCapMaxEventsPerPoll = 64u;
inline constexpr std::uint32_t kCapMaxPollBytes = 64u * 1024u;
inline constexpr std::uint32_t kCapModeProbeSingle = 1u;
inline constexpr std::uint32_t kCapModeProbePair = 2u;
inline constexpr std::uint32_t kCapScopeUser = 1u;
inline constexpr std::uint32_t kCapPhaseEntry = 0u;
inline constexpr std::uint32_t kCapPhaseExit = 1u;
inline constexpr std::uint32_t kCapRegNone = 0u;
inline constexpr std::uint32_t kCapRegRax = 1u;
inline constexpr std::uint32_t kCapRegRcx = 2u;
inline constexpr std::uint32_t kCapRegRdx = 3u;
inline constexpr std::uint32_t kCapRegRbx = 4u;
inline constexpr std::uint32_t kCapRegRsp = 5u;
inline constexpr std::uint32_t kCapRegRbp = 6u;
inline constexpr std::uint32_t kCapRegRsi = 7u;
inline constexpr std::uint32_t kCapRegRdi = 8u;
inline constexpr std::uint32_t kCapRegR8 = 9u;
inline constexpr std::uint32_t kCapRegR9 = 10u;
inline constexpr std::uint32_t kCapRegR10 = 11u;
inline constexpr std::uint32_t kCapRegR11 = 12u;
inline constexpr std::uint32_t kCapRegR12 = 13u;
inline constexpr std::uint32_t kCapRegR13 = 14u;
inline constexpr std::uint32_t kCapRegR14 = 15u;
inline constexpr std::uint32_t kCapRegR15 = 16u;
inline constexpr std::uint32_t kCapLenFixed = 0u;
inline constexpr std::uint32_t kCapLenReg = 1u;
inline constexpr std::uint32_t kCapLenDerefU32 = 2u;
inline constexpr std::uint32_t kCapLenDerefU64 = 3u;
inline constexpr std::uint32_t kCapSlotFlagOnlyIfRaxNz = 1u << 0;
inline constexpr std::uint32_t kCapSlotFlagOnlyIfRaxZero = 1u << 1;
inline constexpr std::uint32_t kCapSlotFlagLenPtrFromEntry = 1u << 2;
inline constexpr std::uint32_t kCapEvtFlagHasEntryRegs = 1u << 0;
inline constexpr std::uint32_t kCapEvtFlagHasExitRegs = 1u << 1;
inline constexpr std::uint32_t kCapEvtFlagHasExitXmm0 = 1u << 2;
inline constexpr std::uint32_t kCapEvtFlagTruncated = 1u << 3;
inline constexpr std::uint32_t kCapEvtFlagPaired = 1u << 4;
inline constexpr std::uint32_t kCapPollFlagPeek = 1u << 0;
inline constexpr std::uint32_t kCapPollKnownFlags = 0x01u;

#pragma pack(push, 8)
struct WireConnectOptions {
  std::uint32_t struct_size;
  std::uint32_t timeout_ms;
  const wchar_t* pipe_name;
  std::uint32_t reserved0;
  std::uint32_t reserved1;
};

struct WireQuicConnectOptions {
  std::uint32_t struct_size;
  std::uint16_t port;
  std::uint16_t reserved0;
  const char* host;
  const char* client_id;
  const char* client_name;
  const wchar_t* server_cert_thumbprint;
  std::uint32_t requested_perms;
  std::uint32_t connect_timeout_ms;
  std::uint32_t approval_timeout_ms;
  std::uint32_t reserved1;
};

struct WireResult {
  std::uint32_t transport_error;
  std::uint32_t wire_status;
  std::int32_t kernel_ntstatus;
  std::uint32_t win32_error;
  std::uint64_t request_id;
};

struct WireQuery {
  std::uint32_t struct_size;
  std::uint32_t process_id;
  std::uint32_t thread_id;
  std::uint32_t register_mask;
  std::uint32_t max_threads;
  std::uint32_t flags;
  std::uint32_t cursor;
  std::uint32_t thread_id_count;
  const std::uint32_t* thread_ids;
};

struct WirePageInfo {
  std::uint32_t struct_size;
  std::uint32_t thread_count;
  std::uint32_t scanned_threads;
  std::uint32_t next_cursor;
  std::uint32_t resp_flags;
  std::uint32_t reserved;
};

struct WireCaptureSlotDesc {
  std::uint8_t ptr_phase;
  std::uint8_t read_phase;
  std::uint8_t base_reg;
  std::uint8_t ptr_deref;
  std::int32_t base_offset;
  std::uint8_t len_kind;
  std::uint8_t len_phase;
  std::uint8_t len_reg;
  std::uint8_t reserved0;
  std::int32_t len_offset;
  std::uint32_t fixed_or_max_bytes;
  std::uint32_t flags;
  std::uint64_t reserved1;
};

struct WireCaptureInstallParams {
  std::uint32_t struct_size;
  std::uint32_t mode;
  std::uint32_t scope;
  std::uint32_t target_pid;
  std::uint64_t process_create_time;
  std::uint64_t target_address;
  std::uint32_t exit_count;
  std::uint32_t slot_count;
  std::uint64_t exit_addresses[kCapMaxExitAddrs];
  WireCaptureSlotDesc slots[kCapMaxSlots];
  char module_name[128];
};

struct WireCapturePollParams {
  std::uint32_t struct_size;
  std::uint32_t reserved0;
  std::uint64_t after_seq;
  std::uint64_t capture_id_filter;
  std::uint32_t process_id_filter;
  std::uint32_t max_events;
  std::uint32_t flags;
  std::uint32_t max_payload_bytes;
};

struct WireCapturePollInfo {
  std::uint32_t struct_size;
  std::uint32_t event_count;
  std::uint32_t payload_bytes;
  std::uint32_t reserved0;
  std::uint64_t last_seq;
  std::uint64_t dropped_events;
  std::uint32_t more_available;
  std::uint32_t reserved;
};

struct WireCaptureSlotResult {
  std::int32_t status;
  std::uint32_t bytes_captured;
  std::uint64_t resolved_va;
  std::uint32_t data_offset;
  std::uint32_t requested_bytes;
};

struct WireCaptureEvent {
  std::uint32_t record_bytes;
  std::uint32_t flags;
  std::uint64_t event_seq;
  std::uint64_t capture_id;
  std::uint64_t timestamp_tsc;
  std::uint32_t process_id;
  std::uint32_t thread_id;
  std::uint64_t target_address;
  std::uint64_t return_address;
  std::uint64_t entry_gpr[16];
  std::uint64_t exit_rax;
  std::uint64_t exit_rdx;
  std::uint8_t exit_xmm0[16];
  std::uint32_t slot_count;
  std::uint32_t reserved;
  WireCaptureSlotResult slots[kCapMaxSlots];
};

struct WireThreadEntry {
  std::uint32_t thread_id;
  std::uint32_t source;
  std::uint32_t valid_mask;
  std::int32_t status;
  std::uint64_t rax;
  std::uint64_t rcx;
  std::uint64_t rdx;
  std::uint64_t rbx;
  std::uint64_t rsp;
  std::uint64_t rbp;
  std::uint64_t rsi;
  std::uint64_t rdi;
  std::uint64_t r8;
  std::uint64_t r9;
  std::uint64_t r10;
  std::uint64_t r11;
  std::uint64_t r12;
  std::uint64_t r13;
  std::uint64_t r14;
  std::uint64_t r15;
  std::uint64_t rip;
  std::uint64_t rflags;
  std::uint16_t cs;
  std::uint16_t ds;
  std::uint16_t es;
  std::uint16_t fs;
  std::uint16_t gs;
  std::uint16_t ss;
  std::uint32_t reserved_seg;
  std::uint64_t fs_base;
  std::uint64_t gs_base;
  std::uint64_t dr0;
  std::uint64_t dr1;
  std::uint64_t dr2;
  std::uint64_t dr3;
  std::uint64_t dr6;
  std::uint64_t dr7;
  std::uint32_t mxcsr;
  std::uint32_t reserved_xmm;
  std::uint8_t xmm[16][16];
  std::uint8_t ymm_hi[16][16];
};
#pragma pack(pop)

static_assert(sizeof(WireConnectOptions) == 24,
              "ATK_CONNECT_OPTIONS size mismatch");
static_assert(sizeof(WireQuicConnectOptions) == 56,
              "ATK_QUIC_CONNECT_OPTIONS size mismatch");
static_assert(sizeof(WireResult) == 24, "ATK_RESULT size mismatch");
static_assert(sizeof(WireQuery) == 40, "ATK_THREAD_CONTEXT_QUERY size mismatch");
static_assert(sizeof(WirePageInfo) == 24,
              "ATK_THREAD_CONTEXT_PAGE_INFO size mismatch");
static_assert(sizeof(WireThreadEntry) == 760,
              "ATK_THREAD_CONTEXT_ENTRY size mismatch");
static_assert(offsetof(WireThreadEntry, ymm_hi) == 504,
              "ATK_THREAD_CONTEXT_ENTRY YmmHi offset mismatch");
static_assert(sizeof(WireCaptureSlotDesc) == 32,
              "ATK_CAPTURE_SLOT_DESC size mismatch");
static_assert(sizeof(WireCaptureInstallParams) == 360,
              "ATK_CAPTURE_INSTALL_PARAMS size mismatch");
static_assert(offsetof(WireCaptureInstallParams, exit_addresses) == 0x28,
              "ATK_CAPTURE_INSTALL_PARAMS ExitAddresses offset mismatch");
static_assert(offsetof(WireCaptureInstallParams, slots) == 0x68,
              "ATK_CAPTURE_INSTALL_PARAMS Slots offset mismatch");
static_assert(offsetof(WireCaptureInstallParams, module_name) == 0xe8,
              "ATK_CAPTURE_INSTALL_PARAMS ModuleName offset mismatch");
static_assert(sizeof(WireCapturePollParams) == 40,
              "ATK_CAPTURE_POLL_PARAMS size mismatch");
static_assert(offsetof(WireCapturePollParams, after_seq) == 0x08,
              "ATK_CAPTURE_POLL_PARAMS AfterSeq offset mismatch");
static_assert(sizeof(WireCapturePollInfo) == 40,
              "ATK_CAPTURE_POLL_INFO size mismatch");
static_assert(offsetof(WireCapturePollInfo, last_seq) == 0x10,
              "ATK_CAPTURE_POLL_INFO LastSeq offset mismatch");
static_assert(sizeof(WireCaptureSlotResult) == 24,
              "ATK_CAPTURE_SLOT_RESULT size mismatch");
static_assert(sizeof(WireCaptureEvent) == 320,
              "ATK_CAPTURE_EVENT size mismatch");
static_assert(offsetof(WireCaptureEvent, entry_gpr) == 0x38,
              "ATK_CAPTURE_EVENT EntryGpr offset mismatch");
static_assert(offsetof(WireCaptureEvent, exit_xmm0) == 0xc8,
              "ATK_CAPTURE_EVENT ExitXmm0 offset mismatch");
static_assert(offsetof(WireCaptureEvent, slot_count) == 0xd8,
              "ATK_CAPTURE_EVENT SlotCount offset mismatch");
static_assert(offsetof(WireCaptureEvent, slots) == 0xe0,
              "ATK_CAPTURE_EVENT Slots offset mismatch");

struct Candidate {
  std::uint32_t thread_id = 0;
  std::uint32_t source = 0;
  std::uint32_t valid_mask = 0;
  std::int32_t status = 0;
  std::array<std::uint8_t, 16> ymm15_hi{};
};

inline std::uint32_t ClampPageThreads(std::uint32_t value) {
  if (value == 0u) return kMaxThreadsPerPage;
  return value > kMaxThreadsPerPage ? kMaxThreadsPerPage : value;
}

inline bool IsNonZeroYmm15(const WireThreadEntry& entry) {
  if ((entry.valid_mask & kMaskYmm) == 0u) return false;
  for (std::size_t i = 0u; i < 16u; ++i) {
    if (entry.ymm_hi[15][i] != 0u) return true;
  }
  return false;
}

// Filters raw driver entries down to unique, non-zero YMM15_hi values.
// Returns true when a new candidate was appended.
inline bool AppendYmmCandidate(const WireThreadEntry& entry,
                               std::vector<Candidate>* candidates) {
  if (!candidates || !IsNonZeroYmm15(entry)) return false;
  for (const auto& existing : *candidates) {
    if (std::memcmp(existing.ymm15_hi.data(), entry.ymm_hi[15], 16u) == 0) {
      return false;
    }
  }
  Candidate candidate{};
  candidate.thread_id = entry.thread_id;
  candidate.source = entry.source;
  candidate.valid_mask = entry.valid_mask;
  candidate.status = entry.status;
  std::memcpy(candidate.ymm15_hi.data(), entry.ymm_hi[15], 16u);
  candidates->push_back(candidate);
  return true;
}

// Parses one ATK_CAPTURE_EVENT record from a capture poll payload stream.
// Validates the fixed header, record bounds and slot payload bounds. Advances
// *cursor to the next 8-byte-aligned record on success.
inline bool ParseCaptureEventRecord(const std::uint8_t* payload,
                                    std::size_t payload_bytes,
                                    std::size_t* cursor,
                                    WireCaptureEvent* out_event,
                                    const std::uint8_t** out_record = nullptr) {
  if (!payload || !cursor || !out_event) return false;
  const std::size_t offset = *cursor;
  if (offset > payload_bytes ||
      payload_bytes - offset < sizeof(WireCaptureEvent)) {
    return false;
  }
  WireCaptureEvent event{};
  std::memcpy(&event, payload + offset, sizeof(event));
  if (event.record_bytes < sizeof(WireCaptureEvent) ||
      event.record_bytes > payload_bytes - offset ||
      (event.record_bytes & 7u) != 0u ||
      event.slot_count > kCapMaxSlots) {
    return false;
  }
  for (std::uint32_t i = 0u; i < event.slot_count; ++i) {
    const WireCaptureSlotResult& slot = event.slots[i];
    if (slot.bytes_captured == 0u) continue;
    if (slot.data_offset < sizeof(WireCaptureEvent) ||
        slot.data_offset > event.record_bytes ||
        slot.bytes_captured > event.record_bytes - slot.data_offset) {
      return false;
    }
  }
  *out_event = event;
  if (out_record) *out_record = payload + offset;
  *cursor = offset + event.record_bytes;
  return true;
}

// C++17 helper for tests/flags: reports whether the response advertises more
// events that should be drained with a follow-up poll using info.last_seq.
inline bool CapturePollHasMore(const WireCapturePollInfo& info) {
  return info.more_available != 0u || info.event_count >= kCapMaxEventsPerPoll;
}

// Returns true when another full-scan page should be requested.
inline bool NextPageCursor(const WirePageInfo& page,
                           std::uint32_t current_cursor,
                           std::uint32_t* next_cursor) {
  if ((page.resp_flags & kRespFlagMore) == 0u) return false;
  if (page.next_cursor == 0u || page.next_cursor <= current_cursor) {
    return false;
  }
  if (next_cursor) *next_cursor = page.next_cursor;
  return true;
}

}  // namespace atk_xstate
