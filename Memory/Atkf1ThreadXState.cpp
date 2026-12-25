#include "Atkf1ThreadXState.h"
#include "Atkf1Chain.h"
#include "Mem.h"

#include <Windows.h>

#include <cstdlib>
#include <cstring>
#include <vector>

namespace {

bool DisabledByEnv() {
  static const bool disabled = []() {
    const char* value = std::getenv("AFG_ATKF1_REMOTE_XSTATE");
    return value && value[0] && std::strcmp(value, "0") == 0;
  }();
  return disabled;
}

HANDLE CurrentLcHandle() {
  const VMM_HANDLE vmm = DmaData::vHandle;
  if (!vmm) return nullptr;
  ULONG64 value = 0;
  if (!VMMDLL_ConfigGet(vmm, VMMDLL_OPT_CORE_LEECHCORE_HANDLE, &value) ||
      value == 0) {
    return nullptr;
  }
  return reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(value));
}

}  // namespace

namespace atkf1_xstate {

bool Available() {
  if (DisabledByEnv() || !mem::UseAtkf1()) return false;
  return CurrentLcHandle() != nullptr;
}

bool Probe(std::uint32_t process_id, std::uint64_t anchor_handle,
           std::uint32_t max_candidates, std::vector<Candidate>* candidates,
           ProbeSummary* summary) {
  ProbeSummary localSummary{};
  ProbeSummary* outSummary = summary ? summary : &localSummary;
  *outSummary = ProbeSummary{};
  if (!candidates) return false;
  candidates->clear();
  if (DisabledByEnv() || !mem::UseAtkf1() || process_id == 0u ||
      anchor_handle > 0x7FFFFFFFFFFFULL) {
    return false;
  }
  HANDLE lc = CurrentLcHandle();
  if (!lc) return false;

  std::vector<std::uint8_t> request;
  if (!BuildRequest(process_id, anchor_handle, max_candidates, &request)) {
    return false;
  }
  PBYTE outBuf = nullptr;
  DWORD outBytes = 0u;
  BOOL ok = FALSE;
  {
    std::lock_guard<std::mutex> commandLock(atkf1_chain::CommandLock());
    ok = LcCommand(
        lc, kLcCommandThreadXState, static_cast<DWORD>(request.size()),
        request.data(), &outBuf, &outBytes);
  }
  bool parsed = false;
  std::int32_t win32Error = 0;
  if (ok && outBuf && outBytes != 0u) {
    parsed = ParseResponse(outBuf, static_cast<std::size_t>(outBytes),
                           max_candidates, candidates, &win32Error);
  }
  if (outBuf) LcMemFree(outBuf);
  if (!parsed) {
    candidates->clear();
    return false;
  }
  outSummary->request_ok = true;
  outSummary->candidate_count = static_cast<std::uint32_t>(candidates->size());
  outSummary->win32_error = win32Error;
  return true;
}

}  // namespace atkf1_xstate
