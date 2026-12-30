#include "AtkVmExitClient.h"

#include <Windows.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace {

using atk_feature::AtkClient;
using atk_feature::AtkInputConfig;
using atk_feature::AtkInputEvent;
using atk_feature::AtkInputStatus;
using atk_feature::AtkProtectStatus;
using atk_feature::AtkResult;
using atk_feature::AtkScreenGuardCtrlResp;
using atk_feature::AtkScreenGuardSummary;
using atk_feature::AtkScreenProtectParams;
using atk_feature::AtkScreenWindowInfo;

constexpr std::uint32_t kTransportOk = 0u;
constexpr std::uint32_t kTransportConnectFailed = 2u;
constexpr std::uint32_t kTransportDisconnected = 3u;
constexpr std::uint32_t kTransportAuthFailed = 12u;
constexpr std::uint32_t kTransportNotSupported = 13u;

// ATK_VMEXIT_CONNECT_OPTIONS (ATK_api.h) mirror.
struct AtkVmExitConnectOptions {
    std::uint32_t struct_size;
    std::uint32_t timeout_ms;
    std::uint32_t has_custom_token;
    std::uint32_t flags;
    std::uint64_t auth_token[2];
    std::uint64_t reserved0;
};
static_assert(sizeof(AtkVmExitConnectOptions) == 40,
              "ATK_VMEXIT_CONNECT_OPTIONS ABI mismatch");

// ATK_DRIVER_INFO (ATK_api.h) mirror, used only by Probe().
struct AtkDriverInfo {
    std::uint32_t lifecycle_state;
    std::uint32_t entry_mode;
    std::uint32_t logical_cpu_count;
    std::uint32_t active_vmx_cpu_count;
    std::uint32_t capability_bits;
    std::uint32_t windows_build_number;
    std::uint32_t max_contiguous_bytes;
    std::uint32_t max_scatter_items;
    std::uint32_t max_scatter_total_bytes;
    std::uint32_t max_scatter_item_bytes;
    std::uint32_t active_hook_count;
    std::uint32_t active_test_page_count;
    std::uint32_t fault_code;
    std::uint32_t fault_cpu_index;
    std::uint64_t max_physical_address;
    std::uint64_t total_vm_exits;
    std::uint64_t total_window_maps;
    std::uint64_t total_hook_hits;
    std::uint32_t vt_enabled;
    std::uint32_t l2_enabled;
    std::uint32_t l2_auth_required;
    std::uint32_t max_chain_items;
    std::uint32_t max_chain_hops;
    std::uint32_t max_chain_total_hops;
    std::uint32_t max_chain_total_bytes;
    std::uint32_t max_vmexit_scatter_total_bytes;
    std::uint32_t max_vmexit_chain_total_hops;
    std::uint32_t max_vmexit_chain_total_bytes;
};
static_assert(sizeof(AtkDriverInfo) == 128, "ATK_DRIVER_INFO ABI mismatch");

// ATK_MEM_RANGE (ATK_abi.h) mirror.
struct AtkMemRange {
    std::uint64_t base_physical_address;
    std::uint64_t length_bytes;
    std::uint32_t memory_type;
    std::uint32_t flags;
};
static_assert(sizeof(AtkMemRange) == 24, "ATK_MEM_RANGE ABI mismatch");

#pragma pack(push, 8)
// ATK_CHAIN_REQ_ITEM (ATK_api.h) mirror. Note the field order differs from
// atk_chain::Item (FinalLength precedes ParentIndex in the public API), so
// items are converted field by field.
struct AtkChainReqItem {
    std::uint64_t dtb;
    std::uint64_t base_address;
    std::int64_t final_offset;
    std::uint32_t flags;
    std::uint32_t hop_count;
    std::uint32_t final_length;
    std::int32_t parent_index;
    std::int64_t offsets[atk_chain::kMaxHops];
    void* output_buffer;
};

// ATK_READ_CHAIN_RESULT (ATK_wire.h) mirror.
struct AtkChainResult {
    std::uint32_t status;
    std::uint32_t failed_hop;
    std::uint32_t bytes_read;
    std::uint32_t data_offset;
    std::uint64_t resolved_address;
};
#pragma pack(pop)
static_assert(sizeof(AtkChainReqItem) == 176,
              "ATK_CHAIN_REQ_ITEM ABI mismatch");
static_assert(sizeof(AtkChainResult) == 24,
              "ATK_READ_CHAIN_RESULT ABI mismatch");

using PfnConnectVmExit = AtkResult(__stdcall*)(
    const AtkVmExitConnectOptions*, AtkClient*);
using PfnDisconnect = void(__stdcall*)(AtkClient);
using PfnQueryInfo = AtkResult(__stdcall*)(AtkClient, AtkDriverInfo*);
using PfnGetMemoryMap = AtkResult(__stdcall*)(
    AtkClient, AtkMemRange*, std::uint32_t, std::uint32_t*, std::uint32_t*);
using PfnReadPhysical = AtkResult(__stdcall*)(
    AtkClient, std::uint64_t, void*, std::uint32_t, std::uint32_t*);
using PfnReadChainBatch = AtkResult(__stdcall*)(
    AtkClient, std::uint32_t, const AtkChainReqItem*, AtkChainResult*);

using PfnInputEnable = AtkResult(__stdcall*)(
    AtkClient, const AtkInputConfig*, std::uint64_t, std::uint64_t,
    AtkInputStatus*);
using PfnInputDisable = AtkResult(__stdcall*)(
    AtkClient, AtkInputStatus*);
using PfnInputConfigure = AtkResult(__stdcall*)(
    AtkClient, const AtkInputConfig*, AtkInputStatus*);
using PfnInputClear = AtkResult(__stdcall*)(
    AtkClient, std::uint32_t, AtkInputStatus*);
using PfnInputQueryStatus = AtkResult(__stdcall*)(
    AtkClient, AtkInputStatus*);
using PfnInputSubmit = AtkResult(__stdcall*)(
    AtkClient, std::uint32_t, const AtkInputEvent*, std::uint32_t*,
    std::uint32_t*);

using PfnScreenProtectWindow = AtkResult(__stdcall*)(
    AtkClient, const AtkScreenProtectParams*, AtkScreenGuardCtrlResp*);
using PfnScreenUnprotectWindow = AtkResult(__stdcall*)(
    AtkClient, std::uint64_t, std::uint32_t, AtkScreenGuardCtrlResp*);
using PfnScreenClearWindows = AtkResult(__stdcall*)(
    AtkClient, std::uint32_t, AtkScreenGuardCtrlResp*);
using PfnScreenGuardQuery = AtkResult(__stdcall*)(
    AtkClient, AtkScreenGuardSummary*, AtkScreenWindowInfo*, std::uint32_t);

using PfnProtectEnableHooks = AtkResult(__stdcall*)(
    AtkClient, std::uint32_t, std::uint32_t, std::uint64_t,
    AtkProtectStatus*);
using PfnProtectDisableHooks = AtkResult(__stdcall*)(
    AtkClient, AtkProtectStatus*);
using PfnProtectAddProcess = AtkResult(__stdcall*)(
    AtkClient, std::uint32_t, std::uint32_t, std::uint32_t,
    AtkProtectStatus*);
using PfnProtectRemoveProcess = AtkResult(__stdcall*)(
    AtkClient, std::uint32_t, AtkProtectStatus*);
using PfnProtectClear = AtkResult(__stdcall*)(AtkClient, AtkProtectStatus*);
using PfnProtectQueryStatus = AtkResult(__stdcall*)(
    AtkClient, AtkProtectStatus*);

using PfnQueryThreadContext = atk_xstate::WireResult(__stdcall*)(
    AtkClient, const atk_xstate::WireQuery*,
    atk_xstate::WireThreadEntry*, atk_xstate::WirePageInfo*);
using PfnProbeInstall = atk_xstate::WireResult(__stdcall*)(
    AtkClient, std::uint32_t, std::uint64_t, std::uint32_t, std::uint64_t*);
using PfnProbeRemove = atk_xstate::WireResult(__stdcall*)(
    AtkClient, std::uint64_t);
using PfnCaptureInstall = atk_xstate::WireResult(__stdcall*)(
    AtkClient, const atk_xstate::WireCaptureInstallParams*, std::uint64_t*);
using PfnCaptureRemove = atk_xstate::WireResult(__stdcall*)(
    AtkClient, std::uint64_t);
using PfnCaptureClear = atk_xstate::WireResult(__stdcall*)(
    AtkClient, std::uint64_t);
using PfnCapturePoll = atk_xstate::WireResult(__stdcall*)(
    AtkClient, const atk_xstate::WireCapturePollParams*, void*,
    std::uint32_t, atk_xstate::WireCapturePollInfo*);

struct Api {
    bool load_attempted = false;
    HMODULE module = nullptr;

    PfnConnectVmExit connect_vmexit = nullptr;
    PfnDisconnect disconnect = nullptr;
    PfnQueryInfo query_info = nullptr;
    PfnGetMemoryMap get_memory_map = nullptr;
    PfnReadPhysical read_physical = nullptr;
    PfnReadChainBatch read_chain_batch = nullptr;

    PfnInputEnable input_enable = nullptr;
    PfnInputDisable input_disable = nullptr;
    PfnInputConfigure input_configure = nullptr;
    PfnInputClear input_clear = nullptr;
    PfnInputQueryStatus input_query_status = nullptr;
    PfnInputSubmit input_submit = nullptr;

    PfnScreenProtectWindow screen_protect_window = nullptr;
    PfnScreenUnprotectWindow screen_unprotect_window = nullptr;
    PfnScreenClearWindows screen_clear_windows = nullptr;
    PfnScreenGuardQuery screen_guard_query = nullptr;

    PfnProtectEnableHooks protect_enable_hooks = nullptr;
    PfnProtectDisableHooks protect_disable_hooks = nullptr;
    PfnProtectAddProcess protect_add_process = nullptr;
    PfnProtectRemoveProcess protect_remove_process = nullptr;
    PfnProtectClear protect_clear = nullptr;
    PfnProtectQueryStatus protect_query_status = nullptr;

    PfnQueryThreadContext query_thread_context = nullptr;
    PfnProbeInstall probe_install = nullptr;
    PfnProbeRemove probe_remove = nullptr;
    PfnCaptureInstall capture_install = nullptr;
    PfnCaptureRemove capture_remove = nullptr;
    PfnCaptureClear capture_clear = nullptr;
    PfnCapturePoll capture_poll = nullptr;
};

Api g_api;
std::mutex g_state_mutex;

struct ClientHolder {
    AtkClient raw = nullptr;

    ~ClientHolder() {
        if (raw && g_api.disconnect) {
            g_api.disconnect(raw);
        }
    }
};

std::shared_ptr<ClientHolder> g_client;

bool ResultOk(const AtkResult& result) {
    return result.transport_error == kTransportOk &&
           result.wire_status == 0u &&
           result.kernel_ntstatus == 0;
}

AtkResult MakeError(std::uint32_t transport_error,
                    std::uint32_t win32_error) {
    AtkResult result{};
    result.transport_error = transport_error;
    result.win32_error = win32_error;
    return result;
}

AtkResult ConnectFailedResult() {
    return MakeError(kTransportConnectFailed, ERROR_NOT_CONNECTED);
}

AtkResult NotSupportedResult() {
    return MakeError(kTransportNotSupported, ERROR_NOT_SUPPORTED);
}

template <typename T>
T Resolve(HMODULE module, const char* name) {
    return reinterpret_cast<T>(
        reinterpret_cast<void*>(GetProcAddress(module, name)));
}

bool LoadApiLocked() {
    if (g_api.load_attempted) return g_api.module != nullptr;
    g_api.load_attempted = true;

    HMODULE module = GetModuleHandleW(L"ATK.dll");
    if (!module) module = LoadLibraryW(L"ATK.dll");
    if (!module) return false;
    g_api.module = module;

    g_api.connect_vmexit =
        Resolve<PfnConnectVmExit>(module, "ATKConnectVmExit");
    g_api.disconnect = Resolve<PfnDisconnect>(module, "ATKDisconnect");
    g_api.query_info = Resolve<PfnQueryInfo>(module, "ATKQueryInfo");
    g_api.get_memory_map =
        Resolve<PfnGetMemoryMap>(module, "ATKGetMemoryMap");
    g_api.read_physical =
        Resolve<PfnReadPhysical>(module, "ATKReadPhysical");
    g_api.read_chain_batch =
        Resolve<PfnReadChainBatch>(module, "ATKReadChainBatch");

    g_api.input_enable = Resolve<PfnInputEnable>(module, "ATKInputEnable");
    g_api.input_disable =
        Resolve<PfnInputDisable>(module, "ATKInputDisable");
    g_api.input_configure =
        Resolve<PfnInputConfigure>(module, "ATKInputConfigure");
    g_api.input_clear = Resolve<PfnInputClear>(module, "ATKInputClear");
    g_api.input_query_status =
        Resolve<PfnInputQueryStatus>(module, "ATKInputQueryStatus");
    g_api.input_submit = Resolve<PfnInputSubmit>(module, "ATKInputSubmit");

    g_api.screen_protect_window = Resolve<PfnScreenProtectWindow>(
        module, "ATKScreenProtectWindow");
    g_api.screen_unprotect_window = Resolve<PfnScreenUnprotectWindow>(
        module, "ATKScreenUnprotectWindow");
    g_api.screen_clear_windows = Resolve<PfnScreenClearWindows>(
        module, "ATKScreenClearWindows");
    g_api.screen_guard_query = Resolve<PfnScreenGuardQuery>(
        module, "ATKScreenGuardQuery");

    g_api.protect_enable_hooks = Resolve<PfnProtectEnableHooks>(
        module, "ATKProtectEnableHooks");
    g_api.protect_disable_hooks = Resolve<PfnProtectDisableHooks>(
        module, "ATKProtectDisableHooks");
    g_api.protect_add_process = Resolve<PfnProtectAddProcess>(
        module, "ATKProtectAddProcess");
    g_api.protect_remove_process = Resolve<PfnProtectRemoveProcess>(
        module, "ATKProtectRemoveProcess");
    g_api.protect_clear =
        Resolve<PfnProtectClear>(module, "ATKProtectClear");
    g_api.protect_query_status = Resolve<PfnProtectQueryStatus>(
        module, "ATKProtectQueryStatus");

    g_api.query_thread_context = Resolve<PfnQueryThreadContext>(
        module, "ATKQueryThreadContext");
    g_api.probe_install =
        Resolve<PfnProbeInstall>(module, "ATKProbeInstall");
    g_api.probe_remove = Resolve<PfnProbeRemove>(module, "ATKProbeRemove");
    g_api.capture_install =
        Resolve<PfnCaptureInstall>(module, "ATKCaptureInstall");
    g_api.capture_remove =
        Resolve<PfnCaptureRemove>(module, "ATKCaptureRemove");
    g_api.capture_clear =
        Resolve<PfnCaptureClear>(module, "ATKCaptureClear");
    g_api.capture_poll = Resolve<PfnCapturePoll>(module, "ATKCapturePoll");

    return g_api.connect_vmexit != nullptr && g_api.disconnect != nullptr;
}

std::shared_ptr<ClientHolder> AcquireClient(AtkResult* out_failure) {
    std::lock_guard<std::mutex> lock(g_state_mutex);
    if (!LoadApiLocked()) {
        if (out_failure) *out_failure = NotSupportedResult();
        return nullptr;
    }
    if (g_client) return g_client;

    AtkClient raw = nullptr;
    AtkVmExitConnectOptions options{};
    options.struct_size = sizeof(options);
    options.timeout_ms = 15000u;
    AtkResult result = g_api.connect_vmexit(&options, &raw);
    if (!ResultOk(result) || !raw) {
        if (raw && g_api.disconnect) g_api.disconnect(raw);
        if (out_failure) *out_failure = result;
        return nullptr;
    }
    auto holder = std::make_shared<ClientHolder>();
    holder->raw = raw;
    g_client = holder;
    return holder;
}

void InvalidateClient() {
    std::shared_ptr<ClientHolder> dropped;
    {
        std::lock_guard<std::mutex> lock(g_state_mutex);
        dropped.swap(g_client);
    }
    // The old client is disconnected when the last in-flight call releases it.
}

void NoteTransportResult(const AtkResult& result) {
    if (result.transport_error == kTransportAuthFailed ||
        result.transport_error == kTransportDisconnected) {
        InvalidateClient();
    }
}

template <typename Fn, typename... Args>
AtkResult CallFeature(Fn Api::*member, Args... args) {
    AtkResult failure{};
    auto client = AcquireClient(&failure);
    if (!client) {
        return (failure.transport_error != 0u || failure.win32_error != 0u)
                   ? failure
                   : ConnectFailedResult();
    }
    Fn fn = g_api.*member;
    if (!fn) return NotSupportedResult();
    AtkResult result = fn(client->raw, args...);
    NoteTransportResult(result);
    return result;
}

template <typename Fn, typename... Args>
atk_xstate::WireResult CallXState(Fn Api::*member, Args... args) {
    atk_xstate::WireResult output{};
    AtkResult failure{};
    auto client = AcquireClient(&failure);
    if (!client) {
        output.transport_error = failure.transport_error != 0u
                                     ? failure.transport_error
                                     : kTransportConnectFailed;
        output.wire_status = failure.wire_status;
        output.kernel_ntstatus = failure.kernel_ntstatus;
        output.win32_error = failure.win32_error;
        output.request_id = failure.request_id;
        return output;
    }
    Fn fn = g_api.*member;
    if (!fn) {
        output.transport_error = kTransportNotSupported;
        output.win32_error = ERROR_NOT_SUPPORTED;
        return output;
    }
    output = fn(client->raw, args...);
    AtkResult result{};
    result.transport_error = output.transport_error;
    result.wire_status = output.wire_status;
    result.kernel_ntstatus = output.kernel_ntstatus;
    result.win32_error = output.win32_error;
    result.request_id = output.request_id;
    NoteTransportResult(result);
    return output;
}

std::string Hex32(std::uint32_t value) {
    char buffer[16]{};
    std::snprintf(buffer, sizeof(buffer), "0x%08X", value);
    return buffer;
}

std::string DescribeFailure(const AtkResult& result) {
    return "(transport=" + std::to_string(result.transport_error) +
           ", kernel=" +
           Hex32(static_cast<std::uint32_t>(result.kernel_ntstatus)) +
           ", win32=" + std::to_string(result.win32_error) + ")";
}

void ConvertChainItem(const atk_chain::Item& source,
                      AtkChainReqItem* destination) {
    *destination = AtkChainReqItem{};
    destination->dtb = source.dtb;
    destination->base_address = source.baseAddress;
    destination->final_offset = source.finalOffset;
    destination->flags = source.flags;
    destination->hop_count = source.hopCount;
    destination->final_length = source.finalLength;
    destination->parent_index = source.parentIndex;
    const std::uint32_t hops = (std::min)(source.hopCount, atk_chain::kMaxHops);
    for (std::uint32_t i = 0u; i < hops; ++i) {
        destination->offsets[i] = source.offsets[i];
    }
    destination->output_buffer = source.outputBuffer;
}

}  // namespace

namespace atk_vmexit {

bool AcquireClientLease(ClientLease* out_lease, AtkResult* out_failure) {
    if (out_lease) {
        out_lease->owner.reset();
        out_lease->client = nullptr;
    }
    if (!out_lease) {
        if (out_failure) *out_failure = MakeError(1u, ERROR_INVALID_PARAMETER);
        return false;
    }

    AtkResult failure{};
    std::shared_ptr<ClientHolder> holder = AcquireClient(&failure);
    if (!holder || !holder->raw) {
        if (out_failure) {
            *out_failure =
                (failure.transport_error != 0u || failure.win32_error != 0u)
                    ? failure
                    : ConnectFailedResult();
        }
        return false;
    }
    out_lease->owner = holder;
    out_lease->client = holder->raw;
    if (out_failure) *out_failure = AtkResult{};
    return true;
}

void InvalidateAuthTokenCache() {
    InvalidateClient();
}

bool HasAuthToken() {
    DWORD type = 0u;
    DWORD size = 0u;
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\ATK\\Runtime",
                     L"VmExitAuthToken", RRF_RT_REG_BINARY, &type, nullptr,
                     &size) != ERROR_SUCCESS ||
        size != 16u) {
        return false;
    }
    std::uint64_t token[2]{};
    DWORD copied = static_cast<DWORD>(sizeof(token));
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\ATK\\Runtime",
                     L"VmExitAuthToken", RRF_RT_REG_BINARY, nullptr, token,
                     &copied) != ERROR_SUCCESS ||
        copied != sizeof(token)) {
        SecureZeroMemory(token, sizeof(token));
        return false;
    }
    const bool present = (token[0] | token[1]) != 0u;
    SecureZeroMemory(token, sizeof(token));
    return present;
}

AtkResult ReadPhysical(std::uint64_t physical_address,
                       void* output,
                       std::uint32_t byte_count,
                       std::uint32_t* out_bytes_transferred) {
    if (out_bytes_transferred) *out_bytes_transferred = 0u;
    if (!output || byte_count == 0u) {
        return MakeError(1u, ERROR_INVALID_PARAMETER);
    }

    AtkResult failure{};
    auto client = AcquireClient(&failure);
    if (!client) {
        return (failure.transport_error != 0u || failure.win32_error != 0u)
                   ? failure
                   : ConnectFailedResult();
    }
    if (!g_api.read_physical) return NotSupportedResult();

    // ATK_PHYS_READ_RESP is 40 bytes before its variable-length Data[]; the
    // VMEXIT mailbox carries the whole ABI response inside 64 KiB.
    constexpr std::uint32_t kMaxChunk = 65536u - 64u;
    auto* destination = static_cast<std::uint8_t*>(output);
    std::uint32_t completed = 0u;
    AtkResult result{};
    while (completed < byte_count) {
        const std::uint32_t chunk =
            (std::min)(byte_count - completed, kMaxChunk);
        std::uint32_t transferred = 0u;
        result = g_api.read_physical(
            client->raw, physical_address + completed,
            destination + completed, chunk, &transferred);
        completed += transferred;
        if (out_bytes_transferred) *out_bytes_transferred = completed;
        if (!ResultOk(result) || transferred != chunk) {
            NoteTransportResult(result);
            return result;
        }
    }
    return result;
}

bool ReadChainBatch(const atk_chain::Item* items,
                    std::size_t count,
                    atk_chain::Result* results) {
    if (!items || !results || count == 0u ||
        count > atk_chain::kVmExitMaxItems) {
        return false;
    }
    for (std::size_t i = 0u; i < count; ++i) {
        results[i] = atk_chain::Result{};
    }

    AtkResult failure{};
    auto client = AcquireClient(&failure);
    if (!client || !g_api.read_chain_batch) return false;

    std::vector<AtkChainReqItem> request(count);
    std::vector<AtkChainResult> response(count);
    for (std::size_t i = 0u; i < count; ++i) {
        ConvertChainItem(items[i], &request[i]);
    }

    AtkResult result = g_api.read_chain_batch(
        client->raw, static_cast<std::uint32_t>(count), request.data(),
        response.data());
    NoteTransportResult(result);
    if (!ResultOk(result)) return false;

    for (std::size_t i = 0u; i < count; ++i) {
        results[i].status = response[i].status;
        results[i].failedHop = response[i].failed_hop;
        results[i].bytesRead = response[i].bytes_read;
        results[i].resolvedAddress = response[i].resolved_address;
    }
    return true;
}

bool Probe(std::string* error) {
    AtkResult failure{};
    auto client = AcquireClient(&failure);
    if (!client) {
        if (error) {
            *error = "ATKConnectVmExit 连接失败" + DescribeFailure(failure) +
                     "；请确认 ATK.dll 已更新并已发布 VmExitAuthToken。";
        }
        return false;
    }
    if (!g_api.query_info || !g_api.get_memory_map ||
        !g_api.read_physical || !g_api.read_chain_batch) {
        if (error) {
            *error = "ATK.dll 缺少 ATKConnectVmExit 数据面导出"
                     "（QueryInfo/GetMemoryMap/ReadPhysical/ReadChainBatch）。";
        }
        return false;
    }

    AtkDriverInfo info{};
    AtkResult result = g_api.query_info(client->raw, &info);
    NoteTransportResult(result);
    if (!ResultOk(result)) {
        if (error) *error = "QUERY_INFO 失败" + DescribeFailure(result);
        return false;
    }
    if (info.max_physical_address == 0u || info.max_contiguous_bytes == 0u) {
        if (error) *error = "QUERY_INFO 返回的物理内存参数无效。";
        return false;
    }

    constexpr std::uint32_t kMaxRanges = 32u;
    AtkMemRange ranges[kMaxRanges]{};
    std::uint32_t returned = 0u;
    std::uint32_t total = 0u;
    result = g_api.get_memory_map(
        client->raw, ranges, kMaxRanges, &returned, &total);
    NoteTransportResult(result);
    if (!ResultOk(result) || returned == 0u || returned > kMaxRanges) {
        if (error) *error = "GET_MEMMAP 失败" + DescribeFailure(result);
        return false;
    }

    std::string last_error = "没有可用的物理内存范围。";
    std::uint32_t attempted = 0u;
    for (std::uint32_t i = 0u; i < returned && attempted < 8u; ++i) {
        if (ranges[i].length_bytes < 8u) continue;
        ++attempted;
        const std::uint64_t address = ranges[i].base_physical_address;
        std::uint8_t bytes[8]{};
        std::uint32_t transferred = 0u;
        result = ReadPhysical(address, bytes, sizeof(bytes), &transferred);
        if (!ResultOk(result) || transferred != sizeof(bytes)) {
            last_error = "READ_PHYS 失败" + DescribeFailure(result);
            continue;
        }

        AtkChainReqItem item{};
        item.base_address = address;
        item.flags = 0u;
        item.hop_count = 0u;
        item.final_length = sizeof(bytes);
        item.output_buffer = bytes;
        AtkChainResult chain_result{};
        result = g_api.read_chain_batch(client->raw, 1u, &item,
                                        &chain_result);
        NoteTransportResult(result);
        if (!ResultOk(result) ||
            chain_result.status != atk_chain::kStatusOk ||
            chain_result.bytes_read != sizeof(bytes)) {
            last_error = "READ_CHAIN 失败" + DescribeFailure(result) +
                         "，状态=" +
                         std::to_string(chain_result.status);
            continue;
        }
        if (error) error->clear();
        return true;
    }
    if (error) *error = "数据面自检失败：" + last_error;
    return false;
}

AtkResult __stdcall InputEnable(
    AtkClient,
    const AtkInputConfig* config,
    std::uint64_t mouse_callback_override,
    std::uint64_t key_callback_override,
    AtkInputStatus* out_status) {
    return CallFeature(&Api::input_enable, config, mouse_callback_override,
                       key_callback_override, out_status);
}

AtkResult __stdcall InputDisable(AtkClient, AtkInputStatus* out_status) {
    return CallFeature(&Api::input_disable, out_status);
}

AtkResult __stdcall InputConfigure(
    AtkClient,
    const AtkInputConfig* config,
    AtkInputStatus* out_status) {
    return CallFeature(&Api::input_configure, config, out_status);
}

AtkResult __stdcall InputClear(
    AtkClient,
    std::uint32_t clear_mask,
    AtkInputStatus* out_status) {
    return CallFeature(&Api::input_clear, clear_mask, out_status);
}

AtkResult __stdcall InputQueryStatus(
    AtkClient,
    AtkInputStatus* out_status) {
    return CallFeature(&Api::input_query_status, out_status);
}

AtkResult __stdcall InputSubmit(
    AtkClient,
    std::uint32_t event_count,
    const AtkInputEvent* events,
    std::uint32_t* out_accepted,
    std::uint32_t* out_rejected) {
    return CallFeature(&Api::input_submit, event_count, events,
                       out_accepted, out_rejected);
}

AtkResult __stdcall ScreenProtectWindow(
    AtkClient,
    const AtkScreenProtectParams* params,
    AtkScreenGuardCtrlResp* out_response) {
    return CallFeature(&Api::screen_protect_window, params, out_response);
}

AtkResult __stdcall ScreenUnprotectWindow(
    AtkClient,
    std::uint64_t hwnd,
    std::uint32_t target_pid,
    AtkScreenGuardCtrlResp* out_response) {
    return CallFeature(&Api::screen_unprotect_window, hwnd, target_pid,
                       out_response);
}

AtkResult __stdcall ScreenClearWindows(
    AtkClient,
    std::uint32_t target_pid,
    AtkScreenGuardCtrlResp* out_response) {
    return CallFeature(&Api::screen_clear_windows, target_pid, out_response);
}

AtkResult __stdcall ScreenGuardQuery(
    AtkClient,
    AtkScreenGuardSummary* out_summary,
    AtkScreenWindowInfo* out_windows,
    std::uint32_t max_windows) {
    return CallFeature(&Api::screen_guard_query, out_summary, out_windows,
                       max_windows);
}

AtkResult __stdcall ProtectEnableHooks(
    AtkClient,
    std::uint32_t hook_mask,
    std::uint32_t nt_read_virtual_memory_ssn,
    std::uint64_t nt_read_virtual_memory_override,
    AtkProtectStatus* out_status) {
    return CallFeature(&Api::protect_enable_hooks, hook_mask,
                       nt_read_virtual_memory_ssn,
                       nt_read_virtual_memory_override, out_status);
}

AtkResult __stdcall ProtectDisableHooks(
    AtkClient,
    AtkProtectStatus* out_status) {
    return CallFeature(&Api::protect_disable_hooks, out_status);
}

AtkResult __stdcall ProtectAddProcess(
    AtkClient,
    std::uint32_t target_pid,
    std::uint32_t process_flags,
    std::uint32_t max_xo_pages,
    AtkProtectStatus* out_status) {
    return CallFeature(&Api::protect_add_process, target_pid, process_flags,
                       max_xo_pages, out_status);
}

AtkResult __stdcall ProtectRemoveProcess(
    AtkClient,
    std::uint32_t target_pid,
    AtkProtectStatus* out_status) {
    return CallFeature(&Api::protect_remove_process, target_pid, out_status);
}

AtkResult __stdcall ProtectClear(
    AtkClient,
    AtkProtectStatus* out_status) {
    return CallFeature(&Api::protect_clear, out_status);
}

AtkResult __stdcall ProtectQueryStatus(
    AtkClient,
    AtkProtectStatus* out_status) {
    return CallFeature(&Api::protect_query_status, out_status);
}

atk_xstate::WireResult __stdcall QueryThreadContext(
    void*,
    const atk_xstate::WireQuery* query,
    atk_xstate::WireThreadEntry* out_entries,
    atk_xstate::WirePageInfo* out_page_info) {
    return CallXState(&Api::query_thread_context, query, out_entries,
                      out_page_info);
}

atk_xstate::WireResult __stdcall ProbeInstall(
    void*,
    std::uint32_t target_pid,
    std::uint64_t target_address,
    std::uint32_t register_mask,
    std::uint64_t* out_hook_id) {
    return CallXState(&Api::probe_install, target_pid, target_address,
                      register_mask, out_hook_id);
}

atk_xstate::WireResult __stdcall ProbeRemove(
    void*,
    std::uint64_t hook_id) {
    return CallXState(&Api::probe_remove, hook_id);
}

atk_xstate::WireResult __stdcall CaptureInstall(
    void*,
    const atk_xstate::WireCaptureInstallParams* params,
    std::uint64_t* out_capture_id) {
    return CallXState(&Api::capture_install, params, out_capture_id);
}

atk_xstate::WireResult __stdcall CaptureRemove(
    void*,
    std::uint64_t capture_id) {
    return CallXState(&Api::capture_remove, capture_id);
}

atk_xstate::WireResult __stdcall CaptureClear(
    void*,
    std::uint64_t capture_id) {
    return CallXState(&Api::capture_clear, capture_id);
}

atk_xstate::WireResult __stdcall CapturePoll(
    void*,
    const atk_xstate::WireCapturePollParams* params,
    void* out_buffer,
    std::uint32_t buffer_bytes,
    atk_xstate::WireCapturePollInfo* out_info) {
    return CallXState(&Api::capture_poll, params, out_buffer, buffer_bytes,
                      out_info);
}

}  // namespace atk_vmexit
