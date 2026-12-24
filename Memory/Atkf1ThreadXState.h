#pragma once
// ATKF1 remote user-mode thread XState probe runtime wrapper.
//
// Reuses the LeechCore handle already owned by VMM (through
// VMMDLL_OPT_CORE_LEECHCORE_HANDLE) and issues
// ATKF1_LC_CMD_THREAD_XSTATE via LcCommand. The ATKF1 agent on the game
// machine performs GetThreadContext(CONTEXT_XSTATE + AVX), so this works both
// for a local agent and for a remote QUIC connection.
#include "Atkf1ThreadXStateWire.h"

#include <cstdint>
#include <vector>

namespace atkf1_xstate {

struct ProbeSummary {
  bool request_ok = false;
  std::uint32_t candidate_count = 0;
  std::int32_t win32_error = 0;
};

// True when the active backend is ATKF1, the probe is not disabled by
// AFG_ATKF1_REMOTE_XSTATE=0 and the VMM LeechCore handle is available.
bool Available();

// Requests candidate YMM15_hi values from the ATKF1 agent for process_id.
// anchor_handle is the ACE shadow context's anchor thread handle (may be 0 to
// enumerate all target threads on the agent). Callers must MAC-verify every
// candidate with ShadowContext::VerifyYmm15Mac before SetKey().
bool Probe(std::uint32_t process_id, std::uint64_t anchor_handle,
           std::uint32_t max_candidates, std::vector<Candidate>* candidates,
           ProbeSummary* summary = nullptr);

}  // namespace atkf1_xstate
