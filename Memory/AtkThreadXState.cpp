#include "AtkThreadXState.h"
#include "AtkBackend.h"
#include "Mem.h"

#include <Windows.h>

#include <cctype>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {

using AtkClient = void*;
using PfnAtkConnect = atk_xstate::WireResult(__stdcall*)(
    const atk_xstate::WireConnectOptions*, AtkClient*);
using PfnAtkConnectQuic = atk_xstate::WireResult(__stdcall*)(
    const atk_xstate::WireQuicConnectOptions*, AtkClient*);
using PfnAtkDisconnect = void(__stdcall*)(AtkClient);
using PfnAtkQueryThreadContext = atk_xstate::WireResult(__stdcall*)(
    AtkClient, const atk_xstate::WireQuery*,
    atk_xstate::WireThreadEntry*, atk_xstate::WirePageInfo*);
using PfnAtkProbeInstall = atk_xstate::WireResult(__stdcall*)(
    AtkClient, std::uint32_t, std::uint64_t, std::uint32_t, std::uint64_t*);
using PfnAtkProbeRemove = atk_xstate::WireResult(__stdcall*)(
    AtkClient, std::uint64_t);
using PfnAtkSessionSetPermissions = atk_xstate::WireResult(__stdcall*)(
    AtkClient, std::uint32_t, std::uint32_t);

struct RuntimeState {
  std::mutex mutex;
  bool api_attempted = false;
  bool api_ok = false;
  HMODULE module = nullptr;
  PfnAtkConnect connect = nullptr;
  PfnAtkConnectQuic connect_quic = nullptr;
  PfnAtkDisconnect disconnect = nullptr;
  PfnAtkQueryThreadContext query_thread_context = nullptr;
  PfnAtkProbeInstall probe_install = nullptr;
  PfnAtkProbeRemove probe_remove = nullptr;
  PfnAtkSessionSetPermissions set_permissions = nullptr;
  AtkClient client = nullptr;
  std::string client_spec;
  bool client_is_quic = false;
};

RuntimeState& State() {
  static RuntimeState state;
  return state;
}

bool DisabledByEnv() {
  static const bool disabled = []() {
    const char* value = std::getenv("AFG_ATK_REMOTE_XSTATE");
    if (!value || !value[0]) value = std::getenv("AFG_ATKF1_REMOTE_XSTATE");
    return value && value[0] && std::strcmp(value, "0") == 0;
  }();
  return disabled;
}

bool EqualsIgnoreCase(const std::string& left, const char* right) {
  if (!right) return false;
  const std::size_t rightLength = std::strlen(right);
  if (left.size() != rightLength) return false;
  for (std::size_t i = 0u; i < left.size(); ++i) {
    const unsigned char a = static_cast<unsigned char>(left[i]);
    const unsigned char b = static_cast<unsigned char>(right[i]);
    if (std::tolower(a) != std::tolower(b)) return false;
  }
  return true;
}

bool ParseHostPort(const std::string& value, std::string* outHost,
                   std::uint16_t* outPort) {
  if (value.empty()) return false;
  std::string host;
  std::string portText;
  if (value[0] == '[') {
    const std::size_t close = value.find(']');
    if (close == std::string::npos) return false;
    host = value.substr(1u, close - 1u);
    if (close + 1u < value.size() && value[close + 1u] == ':') {
      portText = value.substr(close + 2u);
    }
  } else {
    const std::size_t colon = value.rfind(':');
    if (colon != std::string::npos && value.find(':') == colon) {
      host = value.substr(0u, colon);
      portText = value.substr(colon + 1u);
    } else {
      host = value;
    }
  }
  if (host.empty()) return false;
  *outHost = host;
  if (!portText.empty()) {
    const unsigned long port = std::strtoul(portText.c_str(), nullptr, 10);
    if (port == 0u || port > 65535u) return false;
    *outPort = static_cast<std::uint16_t>(port);
  }
  return true;
}

std::wstring AsciiToWide(const std::string& text) {
  std::wstring out;
  out.reserve(text.size());
  for (char c : text) {
    out.push_back(static_cast<wchar_t>(static_cast<unsigned char>(c)));
  }
  return out;
}

struct QuicSpec {
  std::string host;
  std::uint16_t port = atk_xstate::kDefaultQuicPort;
  std::string client_id;
  std::string client_name;
  std::wstring thumbprint;
  std::uint32_t connect_timeout_ms = 10000u;
  std::uint32_t approval_timeout_ms = 65000u;
};

bool ParseQuicSpec(const std::string& spec, QuicSpec* out) {
  if (!out || spec.size() < 3u || _strnicmp(spec.c_str(), "atk", 3u) != 0) {
    return false;
  }
  std::size_t pos = 3u;
  if (spec.compare(3u, 3u, "://") == 0) {
    pos = 6u;
  } else if (spec.size() > 4u && (spec[3] == ':' || spec[3] == '/')) {
    pos = 4u;
  }
  while (pos < spec.size()) {
    const std::size_t comma = spec.find(',', pos);
    const std::size_t end = comma == std::string::npos ? spec.size() : comma;
    const std::string token = spec.substr(pos, end - pos);
    pos = comma == std::string::npos ? spec.size() : comma + 1u;
    const std::size_t eq = token.find('=');
    if (eq == std::string::npos) continue;
    const std::string key = token.substr(0u, eq);
    const std::string value = token.substr(eq + 1u);
    if (EqualsIgnoreCase(key, "quic")) {
      if (!ParseHostPort(value, &out->host, &out->port)) return false;
    } else if (EqualsIgnoreCase(key, "host")) {
      if (value.empty()) return false;
      out->host = value;
    } else if (EqualsIgnoreCase(key, "port")) {
      const unsigned long port = std::strtoul(value.c_str(), nullptr, 10);
      if (port == 0u || port > 65535u) return false;
      out->port = static_cast<std::uint16_t>(port);
    } else if (EqualsIgnoreCase(key, "id")) {
      out->client_id = value;
    } else if (EqualsIgnoreCase(key, "name")) {
      out->client_name = value;
    } else if (EqualsIgnoreCase(key, "thumbprint") ||
               EqualsIgnoreCase(key, "cert")) {
      out->thumbprint = AsciiToWide(value);
    } else if (EqualsIgnoreCase(key, "timeout")) {
      const unsigned long ms = std::strtoul(value.c_str(), nullptr, 10);
      if (ms > 0u) out->connect_timeout_ms = static_cast<std::uint32_t>(ms);
    } else if (EqualsIgnoreCase(key, "approve_timeout")) {
      const unsigned long ms = std::strtoul(value.c_str(), nullptr, 10);
      if (ms > 0u) out->approval_timeout_ms = static_cast<std::uint32_t>(ms);
    }
  }
  return !out->host.empty() && out->port != 0u;
}

bool LoadApiLocked(RuntimeState& state) {
  if (state.api_ok) return true;
  if (state.api_attempted) return false;
  state.api_attempted = true;

  HMODULE module = GetModuleHandleW(L"ATK.dll");
  if (!module) module = LoadLibraryW(L"ATK.dll");
  if (!module) return false;
  state.module = module;
  state.connect = reinterpret_cast<PfnAtkConnect>(
      reinterpret_cast<void*>(GetProcAddress(module, "ATKConnect")));
  state.connect_quic = reinterpret_cast<PfnAtkConnectQuic>(
      reinterpret_cast<void*>(GetProcAddress(module, "ATKConnectQuic")));
  state.disconnect = reinterpret_cast<PfnAtkDisconnect>(
      reinterpret_cast<void*>(GetProcAddress(module, "ATKDisconnect")));
  state.query_thread_context = reinterpret_cast<PfnAtkQueryThreadContext>(
      reinterpret_cast<void*>(GetProcAddress(module, "ATKQueryThreadContext")));
  state.probe_install = reinterpret_cast<PfnAtkProbeInstall>(
      reinterpret_cast<void*>(GetProcAddress(module, "ATKProbeInstall")));
  state.probe_remove = reinterpret_cast<PfnAtkProbeRemove>(
      reinterpret_cast<void*>(GetProcAddress(module, "ATKProbeRemove")));
  state.set_permissions = reinterpret_cast<PfnAtkSessionSetPermissions>(
      reinterpret_cast<void*>(GetProcAddress(module, "ATKSessionSetPermissions")));
  state.api_ok = state.connect && state.connect_quic && state.disconnect &&
                 state.query_thread_context;
  return state.api_ok;
}

void DisconnectLocked(RuntimeState& state) {
  if (state.client && state.disconnect) {
    state.disconnect(state.client);
  }
  state.client = nullptr;
  state.client_spec.clear();
  state.client_is_quic = false;
}

void CopyResult(const atk_xstate::WireResult& source,
                atk_xstate::ProbeSummary* summary) {
  if (!summary) return;
  summary->transport_error = source.transport_error;
  summary->wire_status = source.wire_status;
  summary->kernel_ntstatus = source.kernel_ntstatus;
  summary->win32_error = static_cast<std::int32_t>(source.win32_error);
}

bool ResultOk(const atk_xstate::WireResult& result) {
  return result.transport_error == atk_xstate::kAtkTrOk &&
         result.wire_status == atk_xstate::kAtkWstatusOk &&
         result.kernel_ntstatus == 0;
}

bool EnsureClientLocked(RuntimeState& state,
                        atk_xstate::ProbeSummary* summary) {
  if (!LoadApiLocked(state)) return false;
  const std::string spec = atk_backend::DeviceSpec();
  if (state.client && state.client_spec == spec) return true;
  DisconnectLocked(state);

  atk_backend::Mode mode = atk_backend::Mode::Local;
  if (!atk_backend::ClassifyDeviceSpec(spec.c_str(), &mode) ||
      mode == atk_backend::Mode::L2) {
    return false;
  }

  atk_xstate::WireResult result{};
  if (mode == atk_backend::Mode::Local) {
    atk_xstate::WireConnectOptions options{};
    options.struct_size = sizeof(options);
    options.timeout_ms = 10000u;
    options.pipe_name = L"\\\\.\\pipe\\ATK_Control_v1";
    result = state.connect(&options, &state.client);
  } else {
    QuicSpec quic{};
    if (!ParseQuicSpec(spec, &quic)) return false;
    atk_xstate::WireQuicConnectOptions options{};
    options.struct_size = sizeof(options);
    options.port = quic.port;
    options.host = quic.host.c_str();
    options.client_id = quic.client_id.empty() ? nullptr : quic.client_id.c_str();
    options.client_name =
        quic.client_name.empty() ? nullptr : quic.client_name.c_str();
    options.server_cert_thumbprint =
        quic.thumbprint.empty() ? nullptr : quic.thumbprint.c_str();
    options.requested_perms = atk_xstate::kPermRead | atk_xstate::kPermHook;
    options.connect_timeout_ms = quic.connect_timeout_ms;
    options.approval_timeout_ms = quic.approval_timeout_ms;
    result = state.connect_quic(&options, &state.client);
  }
  if (result.transport_error != atk_xstate::kAtkTrOk || !state.client) {
    if (state.client && state.disconnect) state.disconnect(state.client);
    state.client = nullptr;
    CopyResult(result, summary);
    return false;
  }
  state.client_spec = spec;
  state.client_is_quic = (mode == atk_backend::Mode::Quic);
  return true;
}

bool ExecuteQueryLocked(RuntimeState& state,
                        const atk_xstate::WireQuery* query,
                        atk_xstate::WireThreadEntry* entries,
                        atk_xstate::WirePageInfo* page,
                        atk_xstate::WireResult* outResult,
                        atk_xstate::ProbeSummary* summary) {
  for (int attempt = 0; attempt < 2; ++attempt) {
    if (!EnsureClientLocked(state, summary)) return false;
    *page = atk_xstate::WirePageInfo{};
    page->struct_size = sizeof(*page);
    *outResult =
        state.query_thread_context(state.client, query, entries, page);
    CopyResult(*outResult, summary);
    if (ResultOk(*outResult)) return true;
    if (outResult->transport_error == atk_xstate::kAtkTrOk) return false;
    DisconnectLocked(state);
  }
  return false;
}

}  // namespace

namespace atk_xstate {

bool Available() {
  if (DisabledByEnv() || !mem::UseAtk()) return false;
  atk_backend::Mode mode = atk_backend::Mode::Local;
  if (!atk_backend::ClassifyDeviceSpec(atk_backend::DeviceSpec().c_str(),
                                       &mode) ||
      mode == atk_backend::Mode::L2) {
    return false;
  }
  RuntimeState& state = State();
  std::lock_guard<std::mutex> lock(state.mutex);
  return LoadApiLocked(state);
}

bool ProbeRunningOnly(std::uint32_t process_id, std::uint32_t max_threads,
                      std::vector<Candidate>* candidates,
                      ProbeSummary* summary) {
  ProbeSummary localSummary{};
  ProbeSummary* outSummary = summary ? summary : &localSummary;
  *outSummary = ProbeSummary{};
  if (!candidates) return false;
  candidates->clear();
  if (DisabledByEnv() || !mem::UseAtk() || process_id == 0u) return false;

  const std::uint32_t pageSize = ClampPageThreads(max_threads);
  std::vector<WireThreadEntry> entries(pageSize);
  WirePageInfo page{};
  page.struct_size = sizeof(page);
  WireQuery query{};
  query.struct_size = sizeof(query);
  query.process_id = process_id;
  query.register_mask = kMaskYmm;
  query.max_threads = pageSize;
  query.flags = kFlagRunningOnly;

  RuntimeState& state = State();
  std::lock_guard<std::mutex> lock(state.mutex);
  WireResult result{};
  outSummary->running_only = true;
  if (!ExecuteQueryLocked(state, &query, entries.data(), &page, &result,
                          outSummary)) {
    return false;
  }
  if (page.thread_count > pageSize) {
    outSummary->request_ok = false;
    return false;
  }
  outSummary->request_ok = true;
  outSummary->pages = 1u;
  outSummary->threads_returned = page.thread_count;
  outSummary->threads_scanned = page.scanned_threads;
  outSummary->truncated = (page.resp_flags & kRespFlagTruncated) != 0u;
  for (std::uint32_t i = 0u; i < page.thread_count; ++i) {
    AppendYmmCandidate(entries[i], candidates);
  }
  outSummary->candidate_count =
      static_cast<std::uint32_t>(candidates->size());
  return true;
}

bool ProbeFullScan(std::uint32_t process_id, std::uint32_t max_threads,
                   std::vector<Candidate>* candidates,
                   ProbeSummary* summary) {
  ProbeSummary localSummary{};
  ProbeSummary* outSummary = summary ? summary : &localSummary;
  *outSummary = ProbeSummary{};
  if (!candidates) return false;
  candidates->clear();
  if (DisabledByEnv() || !mem::UseAtk() || process_id == 0u) return false;

  const std::uint32_t pageSize = ClampPageThreads(max_threads);
  std::vector<WireThreadEntry> entries(pageSize);
  std::vector<Candidate> collected;
  std::uint32_t cursor = 0u;
  ProbeSummary accum{};

  RuntimeState& state = State();
  std::lock_guard<std::mutex> lock(state.mutex);
  for (;;) {
    WirePageInfo page{};
    page.struct_size = sizeof(page);
    WireQuery query{};
    query.struct_size = sizeof(query);
    query.process_id = process_id;
    query.register_mask = kMaskYmm;
    query.max_threads = pageSize;
    query.flags = 0u;
    query.cursor = cursor;

    WireResult result{};
    if (!ExecuteQueryLocked(state, &query, entries.data(), &page, &result,
                            &accum)) {
      accum.request_ok = false;
      if (summary) *summary = accum;
      return false;
    }
    if (page.thread_count > pageSize) {
      accum.request_ok = false;
      if (summary) *summary = accum;
      return false;
    }
    accum.request_ok = true;
    accum.pages++;
    accum.threads_returned += page.thread_count;
    accum.threads_scanned += page.scanned_threads;
    if ((page.resp_flags & kRespFlagTruncated) != 0u) {
      accum.truncated = true;
    }
    for (std::uint32_t i = 0u; i < page.thread_count; ++i) {
      AppendYmmCandidate(entries[i], &collected);
    }

    std::uint32_t nextCursor = 0u;
    if (!NextPageCursor(page, cursor, &nextCursor)) break;
    cursor = nextCursor;
  }

  *candidates = std::move(collected);
  accum.candidate_count = static_cast<std::uint32_t>(candidates->size());
  if (summary) *summary = accum;
  return true;
}

bool ProbeEpt(std::uint32_t process_id, std::uint64_t target_va,
              std::uint32_t wait_ms, std::uint32_t max_threads,
              std::vector<Candidate>* candidates,
              ProbeSummary* summary) {
  ProbeSummary localSummary{};
  ProbeSummary* outSummary = summary ? summary : &localSummary;
  *outSummary = ProbeSummary{};
  if (!candidates) return false;
  candidates->clear();
  if (DisabledByEnv() || !mem::UseAtk() || process_id == 0u ||
      target_va == 0u || target_va > 0x00007FFFFFFFFFFFULL) {
    return false;
  }

  const std::uint32_t pageSize = ClampPageThreads(max_threads);
  std::vector<WireThreadEntry> entries(pageSize);
  RuntimeState& state = State();
  std::lock_guard<std::mutex> lock(state.mutex);
  outSummary->ept_probe = true;
  if (!EnsureClientLocked(state, outSummary)) return false;
  if (!state.probe_install || !state.probe_remove) return false;

  if (!state.client_is_quic) {
    if (!state.set_permissions) return false;
    WireResult grant = state.set_permissions(state.client, kPermHook, 1u);
    if (!ResultOk(grant)) {
      CopyResult(grant, outSummary);
      return false;
    }
  }

  std::uint64_t probe_id = 0u;
  WireResult install = state.probe_install(
      state.client, process_id, target_va, kMaskYmm, &probe_id);
  if (!ResultOk(install) || probe_id == 0u) {
    CopyResult(install, outSummary);
    return false;
  }

  bool any_query_ok = false;
  bool truncated = false;
  std::uint32_t poll_pages = 0u;
  std::uint32_t last_returned = 0u;
  std::uint32_t last_scanned = 0u;
  const auto deadline = std::chrono::steady_clock::now() +
                        std::chrono::milliseconds(wait_ms);
  for (;;) {
    std::uint32_t cursor = 0u;
    std::uint32_t query_pages = 0u;
    std::uint32_t returned_this_poll = 0u;
    std::uint32_t scanned_this_poll = 0u;
    bool truncated_this_poll = false;
    std::vector<Candidate> poll_candidates;
    bool poll_ok = true;
    for (;;) {
      WirePageInfo page{};
      page.struct_size = sizeof(page);
      WireQuery query{};
      query.struct_size = sizeof(query);
      query.process_id = process_id;
      query.register_mask = kMaskYmm;
      query.max_threads = pageSize;
      query.flags = kFlagProbeCache;
      query.cursor = cursor;
      WireResult result{};
      if (!ExecuteQueryLocked(state, &query, entries.data(), &page, &result,
                              outSummary)) {
        poll_ok = false;
        break;
      }
      if (page.thread_count > pageSize) {
        poll_ok = false;
        outSummary->request_ok = false;
        break;
      }
      ++query_pages;
      returned_this_poll += page.thread_count;
      scanned_this_poll += page.scanned_threads;
      if ((page.resp_flags & kRespFlagTruncated) != 0u) {
        truncated_this_poll = true;
      }
      for (std::uint32_t i = 0u; i < page.thread_count; ++i) {
        AppendYmmCandidate(entries[i], &poll_candidates);
      }
      std::uint32_t next_cursor = 0u;
      if (!NextPageCursor(page, cursor, &next_cursor)) break;
      cursor = next_cursor;
    }
    if (!poll_ok) break;
    any_query_ok = true;
    poll_pages += query_pages;
    last_returned = returned_this_poll;
    last_scanned = scanned_this_poll;
    truncated = truncated || truncated_this_poll;
    if (!poll_candidates.empty()) {
      *candidates = std::move(poll_candidates);
      break;
    }
    if (wait_ms == 0u || std::chrono::steady_clock::now() >= deadline) break;
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }

  // Always remove the probe (with one retry) so its per-hit EPT exit cost
  // only exists during the short key-acquisition window.
  WireResult remove = state.probe_remove(state.client, probe_id);
  if (!ResultOk(remove)) {
    remove = state.probe_remove(state.client, probe_id);
  }

  outSummary->request_ok = any_query_ok;
  outSummary->pages = poll_pages;
  outSummary->threads_returned = last_returned;
  outSummary->threads_scanned = last_scanned;
  outSummary->truncated = truncated;
  outSummary->candidate_count = static_cast<std::uint32_t>(candidates->size());
  if (!any_query_ok) {
    return false;
  }
  if (!ResultOk(remove)) {
    CopyResult(remove, outSummary);
  }
  return true;
}

bool Probe(std::uint32_t process_id, std::uint64_t anchor_handle,
           std::uint32_t max_candidates, std::vector<Candidate>* candidates,
           ProbeSummary* summary) {
  (void)anchor_handle;
  (void)max_candidates;
  ProbeSummary localSummary{};
  ProbeSummary* outSummary = summary ? summary : &localSummary;
  *outSummary = ProbeSummary{};
  if (!candidates) return false;
  candidates->clear();

  ProbeSummary runningSummary{};
  if (ProbeRunningOnly(process_id, kMaxThreadsPerPage, candidates,
                       &runningSummary) &&
      !candidates->empty()) {
    *outSummary = runningSummary;
    return true;
  }

  ProbeSummary fullSummary{};
  if (ProbeFullScan(process_id, kMaxThreadsPerPage, candidates,
                    &fullSummary)) {
    *outSummary = fullSummary;
    return true;
  }
  *outSummary = runningSummary.request_ok ? runningSummary : fullSummary;
  candidates->clear();
  return false;
}

}  // namespace atk_xstate
