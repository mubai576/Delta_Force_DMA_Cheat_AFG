#pragma once
// Protocol for the ATKF1 agent-side user-mode thread XState probe.
//
// Mirrors D:\Project\driver\ATKF1\shared\include\atkf1_wire.h:
//   ATKF1_LC_CMD_THREAD_XSTATE, ATKF1_THREAD_XSTATE_REQ,
//   ATKF1_THREAD_XSTATE_CANDIDATE, ATKF1_THREAD_XSTATE_RESP.
//
// Used when the client runs on another machine through QUIC: local user-mode
// GetThreadContext probing cannot see threads of the remote game process, so
// the agent duplicates the ACE anchor thread handle (or enumerates target
// threads), reads each thread's YMM15_hi and returns candidates for the client
// to MAC-verify with ShadowContext::VerifyYmm15Mac.
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace atkf1_xstate {

inline constexpr std::uint64_t kLcCommandThreadXState = 0x41544B4600000002ULL;
inline constexpr std::uint32_t kMaxCandidates = 32u;
inline constexpr std::uint32_t kFlagAnchor = 1u << 0;
inline constexpr std::uint32_t kFlagDriver = 1u << 1;
inline constexpr std::uint32_t kKnownFlags = kFlagAnchor | kFlagDriver;

#pragma pack(push, 8)
struct WireRequest {
  std::uint32_t process_id;
  std::uint32_t max_candidates;
  std::uint64_t thread_handle;
  std::uint32_t flags;
  std::uint32_t reserved;
};

struct WireCandidate {
  std::uint32_t thread_id;
  std::uint32_t flags;
  std::uint8_t ymm15_hi[16];
  std::uint64_t reserved;
};

struct WireResponseHeader {
  std::uint32_t candidate_count;
  std::uint32_t reserved;
  std::int32_t win32_error;
  std::uint32_t reserved2;
};
#pragma pack(pop)

static_assert(sizeof(WireRequest) == 24, "ATKF1_THREAD_XSTATE_REQ size mismatch");
static_assert(sizeof(WireCandidate) == 32,
              "ATKF1_THREAD_XSTATE_CANDIDATE size mismatch");
static_assert(sizeof(WireResponseHeader) == 16,
              "ATKF1_THREAD_XSTATE_RESP header size mismatch");

struct Candidate {
  std::uint32_t thread_id = 0;
  std::uint32_t flags = 0;
  std::array<std::uint8_t, 16> ymm15_hi{};
};

inline std::uint32_t ClampMaxCandidates(std::uint32_t value) {
  if (value == 0u) return 1u;
  return value > kMaxCandidates ? kMaxCandidates : value;
}

inline bool BuildRequest(std::uint32_t process_id, std::uint64_t anchor_handle,
                         std::uint32_t max_candidates,
                         std::vector<std::uint8_t>* out) {
  if (!out || process_id == 0u || anchor_handle > 0x7FFFFFFFFFFFULL) {
    return false;
  }
  WireRequest wire{};
  wire.process_id = process_id;
  wire.max_candidates = ClampMaxCandidates(max_candidates);
  wire.thread_handle = anchor_handle;
  wire.flags = anchor_handle != 0u ? kFlagAnchor : 0u;
  wire.reserved = 0u;
  out->assign(sizeof(wire), 0u);
  std::memcpy(out->data(), &wire, sizeof(wire));
  return true;
}

// Validates and parses the inner ATKF1_THREAD_XSTATE_RESP payload returned by
// LcCommand(ATKF1_LC_CMD_THREAD_XSTATE). On protocol error returns false and
// leaves candidates empty; per-request failure codes are carried by
// wire.win32_error with candidate_count == 0.
inline bool ParseResponse(const std::uint8_t* response,
                          std::size_t response_bytes,
                          std::uint32_t max_candidates,
                          std::vector<Candidate>* candidates,
                          std::int32_t* win32_error) {
  if (!response || !candidates ||
      response_bytes < sizeof(WireResponseHeader)) {
    return false;
  }
  WireResponseHeader header{};
  std::memcpy(&header, response, sizeof(header));
  if (header.reserved != 0u || header.reserved2 != 0u) return false;
  if (header.candidate_count > kMaxCandidates) return false;
  const std::uint32_t limit =
      max_candidates == 0u ? kMaxCandidates : ClampMaxCandidates(max_candidates);
  if (header.candidate_count > limit) return false;
  const std::size_t expected =
      sizeof(header) +
      static_cast<std::size_t>(header.candidate_count) * sizeof(WireCandidate);
  if (response_bytes != expected) return false;

  candidates->clear();
  candidates->reserve(header.candidate_count);
  for (std::uint32_t i = 0u; i < header.candidate_count; ++i) {
    WireCandidate wire{};
    std::memcpy(&wire,
                response + sizeof(header) +
                    static_cast<std::size_t>(i) * sizeof(WireCandidate),
                sizeof(wire));
    if ((wire.flags & ~kKnownFlags) != 0u || wire.reserved != 0u) {
      candidates->clear();
      return false;
    }
    Candidate candidate{};
    candidate.thread_id = wire.thread_id;
    candidate.flags = wire.flags;
    std::memcpy(candidate.ymm15_hi.data(), wire.ymm15_hi, 16u);
    candidates->push_back(candidate);
  }
  if (win32_error) *win32_error = header.win32_error;
  return true;
}

}  // namespace atkf1_xstate
