#include "AtkFeatureRuntime.h"

#include "AtkEventBus.h"
#include "AtkFeatureWire.h"
#include "AtkVmExitClient.h"
#include "../../Function/Logger.h"
#include "../../Memory/AtkBackend.h"
#include "../../Memory/Mem.h"

#include <Windows.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>

namespace {

using namespace atk_feature;
using namespace atk_features;
using Clock = std::chrono::steady_clock;

constexpr std::uint32_t kPermRead = 1u << 0;
constexpr std::uint32_t kPermWrite = 1u << 1;
constexpr std::uint32_t kPermHook = 1u << 2;
constexpr std::uint32_t kPermLifecycle = 1u << 3;

constexpr std::uint32_t kTransportOk = 0u;
constexpr std::uint32_t kWireStatusOk = 0u;

constexpr std::uint32_t kInputKindMouse = 1u;
constexpr std::uint32_t kInputKindKeyboard = 2u;
constexpr std::uint32_t kInputClearAll = 3u;

using PfnConnect = AtkResult(__stdcall*)(const AtkConnectOptions*, AtkClient*);
using PfnConnectQuic = AtkResult(__stdcall*)(
    const AtkQuicConnectOptions*, AtkClient*);
using PfnDisconnect = void(__stdcall*)(AtkClient);
using PfnSetPermissions = AtkResult(__stdcall*)(
    AtkClient, std::uint32_t, std::uint32_t);
using PfnVtEnable = AtkResult(__stdcall*)(
    AtkClient, AtkAdminLifecycleResp*);

using PfnInputEnable = AtkResult(__stdcall*)(
    AtkClient, const AtkInputConfig*, std::uint64_t, std::uint64_t,
    AtkInputStatus*);
using PfnInputDisable = AtkResult(__stdcall*)(AtkClient, AtkInputStatus*);
using PfnInputConfigure = AtkResult(__stdcall*)(
    AtkClient, const AtkInputConfig*, AtkInputStatus*);
using PfnInputClear = AtkResult(__stdcall*)(
    AtkClient, std::uint32_t, AtkInputStatus*);
using PfnInputQueryStatus = AtkResult(__stdcall*)(AtkClient, AtkInputStatus*);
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
    AtkClient, std::uint32_t, std::uint32_t, std::uint64_t, AtkProtectStatus*);
using PfnProtectDisableHooks = AtkResult(__stdcall*)(
    AtkClient, AtkProtectStatus*);
using PfnProtectAddProcess = AtkResult(__stdcall*)(
    AtkClient, std::uint32_t, std::uint32_t, std::uint32_t, AtkProtectStatus*);
using PfnProtectRemoveProcess = AtkResult(__stdcall*)(
    AtkClient, std::uint32_t, AtkProtectStatus*);
using PfnProtectClear = AtkResult(__stdcall*)(AtkClient, AtkProtectStatus*);
using PfnProtectQueryStatus = AtkResult(__stdcall*)(
    AtkClient, AtkProtectStatus*);

struct Api {
    HMODULE module = nullptr;
    bool load_attempted = false;
    bool core_ok = false;
    bool input_ok = false;
    bool screen_ok = false;
    bool protect_ok = false;

    PfnConnect connect = nullptr;
    PfnConnectQuic connect_quic = nullptr;
    PfnDisconnect disconnect = nullptr;
    PfnSetPermissions set_permissions = nullptr;
    PfnVtEnable vt_enable = nullptr;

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
};

struct FeatureCalls {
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
};

struct Runtime {
    mutable std::mutex state_mutex;
    std::mutex api_mutex;
    std::condition_variable wake;
    std::thread worker;
    bool running = false;
    bool stop_requested = false;

    Settings desired{};
    std::uint64_t generation = 0u;
    std::uint64_t reconciled_generation = UINT64_MAX;
    bool retry_pending = false;
    bool reconnect_requested = false;
    Clock::time_point next_retry{};
    std::uintptr_t overlay_hwnd = 0u;
    Status status{};
    std::atomic<bool> input_mouse_ready{false};
    std::atomic<bool> input_key_ready{false};

    Api api{};
    FeatureCalls calls{};
    AtkClient client = nullptr;
    std::string client_spec;
    bool client_local = false;
    bool client_vmcall = false;
    bool vt_attempted = false;
    bool vt_enabled = false;

    bool input_active = false;
    HidSettings applied_hid{};

    bool screen_active = false;
    ScreenSettings applied_screen{};
    std::uintptr_t screen_hwnd = 0u;

    bool protect_hooks_active = false;
    std::uint32_t applied_hook_mask = 0u;
    bool protect_active = false;
    std::uint32_t applied_protect_flags = 0u;
    std::uint32_t applied_max_xo_pages = 0u;
};

Runtime& R() {
    static Runtime runtime;
    return runtime;
}

std::string Format(const char* format, ...) {
    char buffer[256]{};
    va_list args;
    va_start(args, format);
    std::vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    return buffer;
}

template <typename Fn>
void UpdateStatus(Runtime& runtime, Fn&& fn) {
    std::lock_guard<std::mutex> lock(runtime.state_mutex);
    fn(runtime.status);
}

void SetStateField(Runtime& runtime, std::string Status::*member,
                   const std::string& value, const char* label, bool warn) {
    bool changed = false;
    {
        std::lock_guard<std::mutex> lock(runtime.state_mutex);
        std::string& current = runtime.status.*member;
        if (current != value) {
            current = value;
            changed = true;
        }
    }
    if (!changed) return;
    if (warn) {
        LOG_WARN("ATK安全", "%s：%s", label, value.c_str());
    } else {
        LOG_INFO("ATK安全", "%s：%s", label, value.c_str());
    }
}

void SetConnectionState(Runtime& runtime, const std::string& value,
                        bool warn = false) {
    SetStateField(runtime, &Status::connection_state, value, "连接状态", warn);
}

void SetInputState(Runtime& runtime, const std::string& value,
                   bool warn = false) {
    SetStateField(runtime, &Status::input_state, value, "HID 输入", warn);
}

void SetScreenState(Runtime& runtime, const std::string& value,
                    bool warn = false) {
    SetStateField(runtime, &Status::screen_state, value, "反截图", warn);
}

void SetProtectState(Runtime& runtime, const std::string& value,
                     bool warn = false) {
    SetStateField(runtime, &Status::protect_state, value, "应用保护", warn);
}

void SetInputReady(Runtime& runtime, bool mouse_ready, bool key_ready) {
    runtime.input_mouse_ready.store(mouse_ready, std::memory_order_release);
    runtime.input_key_ready.store(key_ready, std::memory_order_release);
    UpdateStatus(runtime, [&](Status& status) {
        status.input_active = mouse_ready || key_ready;
    });
}

void SetInputReadyFromStatus(Runtime& runtime, const AtkInputStatus& status,
                             const HidSettings& desired) {
    const bool injection_enabled = desired.enabled && status.enabled != 0u;
    SetInputReady(
        runtime,
        injection_enabled && desired.mouse && status.mouse_hook_active != 0u,
        injection_enabled && desired.keyboard &&
            status.keyboard_hook_active != 0u);
}

void ClearInputReady(Runtime& runtime) {
    runtime.input_mouse_ready.store(false, std::memory_order_release);
    runtime.input_key_ready.store(false, std::memory_order_release);
    UpdateStatus(runtime, [](Status& status) { status.input_active = false; });
}

void SetScreenActive(Runtime& runtime, bool active) {
    UpdateStatus(runtime, [&](Status& status) { status.screen_active = active; });
}

void SetProtectActive(Runtime& runtime, bool active) {
    UpdateStatus(runtime, [&](Status& status) { status.protect_active = active; });
}

const char* TransportErrorName(std::uint32_t code) {
    switch (code) {
        case 0u: return "OK";
        case 1u: return "INVALID_ARG";
        case 2u: return "CONNECT_FAILED";
        case 3u: return "DISCONNECTED";
        case 4u: return "PROTOCOL_ERROR";
        case 5u: return "TLS_ERROR";
        case 6u: return "TIMEOUT";
        case 7u: return "NON_LOOPBACK";
        case 8u: return "NO_MEMORY";
        case 9u: return "QUIC_ERROR";
        case 10u: return "APPROVAL_DENIED";
        case 11u: return "L2_ERROR";
        case 12u: return "AUTH_FAILED";
        case 13u: return "NOT_SUPPORTED";
        default: return "UNKNOWN";
    }
}

bool ResultOk(const AtkResult& result) {
    return result.transport_error == kTransportOk &&
           result.wire_status == kWireStatusOk &&
           result.kernel_ntstatus == 0;
}

bool IsTransportFailure(const AtkResult& result) {
    return result.transport_error != kTransportOk;
}

std::string DescribeResult(const AtkResult& result) {
    if (ResultOk(result)) return "成功";
    if (result.transport_error != 0u) {
        return Format("传输=%s(%u)，Win32=%u",
                      TransportErrorName(result.transport_error),
                      result.transport_error, result.win32_error);
    }
    if (result.wire_status != 0u) {
        return Format("协议状态=%u，内核=0x%08X",
                      result.wire_status,
                      static_cast<std::uint32_t>(result.kernel_ntstatus));
    }
    if (result.kernel_ntstatus != 0) {
        const std::uint32_t kernel =
            static_cast<std::uint32_t>(result.kernel_ntstatus);
        std::string text = Format("内核状态=0x%08X", kernel);
        if (kernel == 0xC00000C0u) {
            text += "（设备未就绪，请确认 VT 已启用且 ATK 驱动已更新）";
        } else if (kernel == 0xC0000022u) {
            text += "（权限不足，请以管理员身份运行）";
        }
        return text;
    }
    return Format("Win32=%u", result.win32_error);
}

template <typename T>
T Resolve(HMODULE module, const char* name) {
    return reinterpret_cast<T>(
        reinterpret_cast<void*>(GetProcAddress(module, name)));
}

bool LoadApiLocked(Runtime& runtime) {
    Api& api = runtime.api;
    if (api.load_attempted) return api.module != nullptr;
    api.load_attempted = true;
    api.module = GetModuleHandleW(L"ATK.dll");
    if (!api.module) api.module = LoadLibraryW(L"ATK.dll");
    if (!api.module) {
        const DWORD error = GetLastError();
        SetConnectionState(
            runtime, Format("无法加载 ATK.dll（Win32=%lu）", error), true);
        return false;
    }

    api.connect = Resolve<PfnConnect>(api.module, "ATKConnect");
    api.connect_quic = Resolve<PfnConnectQuic>(api.module, "ATKConnectQuic");
    api.disconnect = Resolve<PfnDisconnect>(api.module, "ATKDisconnect");
    api.set_permissions =
        Resolve<PfnSetPermissions>(api.module, "ATKSessionSetPermissions");
    api.vt_enable = Resolve<PfnVtEnable>(api.module, "ATKVtEnable");

    api.input_enable =
        Resolve<PfnInputEnable>(api.module, "ATKInputEnable");
    api.input_disable =
        Resolve<PfnInputDisable>(api.module, "ATKInputDisable");
    api.input_configure =
        Resolve<PfnInputConfigure>(api.module, "ATKInputConfigure");
    api.input_clear = Resolve<PfnInputClear>(api.module, "ATKInputClear");
    api.input_query_status =
        Resolve<PfnInputQueryStatus>(api.module, "ATKInputQueryStatus");
    api.input_submit =
        Resolve<PfnInputSubmit>(api.module, "ATKInputSubmit");

    api.screen_protect_window = Resolve<PfnScreenProtectWindow>(
        api.module, "ATKScreenProtectWindow");
    api.screen_unprotect_window = Resolve<PfnScreenUnprotectWindow>(
        api.module, "ATKScreenUnprotectWindow");
    api.screen_clear_windows = Resolve<PfnScreenClearWindows>(
        api.module, "ATKScreenClearWindows");
    api.screen_guard_query =
        Resolve<PfnScreenGuardQuery>(api.module, "ATKScreenGuardQuery");

    api.protect_enable_hooks = Resolve<PfnProtectEnableHooks>(
        api.module, "ATKProtectEnableHooks");
    api.protect_disable_hooks = Resolve<PfnProtectDisableHooks>(
        api.module, "ATKProtectDisableHooks");
    api.protect_add_process = Resolve<PfnProtectAddProcess>(
        api.module, "ATKProtectAddProcess");
    api.protect_remove_process = Resolve<PfnProtectRemoveProcess>(
        api.module, "ATKProtectRemoveProcess");
    api.protect_clear =
        Resolve<PfnProtectClear>(api.module, "ATKProtectClear");
    api.protect_query_status = Resolve<PfnProtectQueryStatus>(
        api.module, "ATKProtectQueryStatus");

    api.core_ok = api.connect && api.connect_quic && api.disconnect &&
                  api.set_permissions;
    api.input_ok = api.input_enable && api.input_disable &&
                   api.input_configure && api.input_clear &&
                   api.input_query_status && api.input_submit;
    api.screen_ok = api.screen_protect_window &&
                    api.screen_unprotect_window &&
                    api.screen_clear_windows && api.screen_guard_query;
    api.protect_ok = api.protect_enable_hooks &&
                     api.protect_disable_hooks &&
                     api.protect_add_process &&
                     api.protect_remove_process && api.protect_clear &&
                     api.protect_query_status;

    UpdateStatus(runtime, [](Status& status) { status.api_loaded = true; });
    if (!api.core_ok) {
        SetConnectionState(
            runtime, "ATK.dll 缺少连接/会话基础 API，请更新运行库", true);
    }
    return api.core_ok;
}

void SelectFeatureCalls(Runtime& runtime, atk_backend::Mode mode) {
    runtime.calls = FeatureCalls{};
    if (mode == atk_backend::Mode::Vmcall) {
        runtime.calls.input_enable = &atk_vmexit::InputEnable;
        runtime.calls.input_disable = &atk_vmexit::InputDisable;
        runtime.calls.input_configure = &atk_vmexit::InputConfigure;
        runtime.calls.input_clear = &atk_vmexit::InputClear;
        runtime.calls.input_query_status = &atk_vmexit::InputQueryStatus;
        runtime.calls.input_submit = &atk_vmexit::InputSubmit;
        runtime.calls.screen_protect_window =
            &atk_vmexit::ScreenProtectWindow;
        runtime.calls.screen_unprotect_window =
            &atk_vmexit::ScreenUnprotectWindow;
        runtime.calls.screen_clear_windows =
            &atk_vmexit::ScreenClearWindows;
        runtime.calls.screen_guard_query =
            &atk_vmexit::ScreenGuardQuery;
        runtime.calls.protect_enable_hooks =
            &atk_vmexit::ProtectEnableHooks;
        runtime.calls.protect_disable_hooks =
            &atk_vmexit::ProtectDisableHooks;
        runtime.calls.protect_add_process =
            &atk_vmexit::ProtectAddProcess;
        runtime.calls.protect_remove_process =
            &atk_vmexit::ProtectRemoveProcess;
        runtime.calls.protect_clear = &atk_vmexit::ProtectClear;
        runtime.calls.protect_query_status =
            &atk_vmexit::ProtectQueryStatus;
        return;
    }

    runtime.calls.input_enable = runtime.api.input_enable;
    runtime.calls.input_disable = runtime.api.input_disable;
    runtime.calls.input_configure = runtime.api.input_configure;
    runtime.calls.input_clear = runtime.api.input_clear;
    runtime.calls.input_query_status = runtime.api.input_query_status;
    runtime.calls.input_submit = runtime.api.input_submit;
    runtime.calls.screen_protect_window =
        runtime.api.screen_protect_window;
    runtime.calls.screen_unprotect_window =
        runtime.api.screen_unprotect_window;
    runtime.calls.screen_clear_windows = runtime.api.screen_clear_windows;
    runtime.calls.screen_guard_query = runtime.api.screen_guard_query;
    runtime.calls.protect_enable_hooks =
        runtime.api.protect_enable_hooks;
    runtime.calls.protect_disable_hooks =
        runtime.api.protect_disable_hooks;
    runtime.calls.protect_add_process = runtime.api.protect_add_process;
    runtime.calls.protect_remove_process =
        runtime.api.protect_remove_process;
    runtime.calls.protect_clear = runtime.api.protect_clear;
    runtime.calls.protect_query_status = runtime.api.protect_query_status;
}

bool EqualsIgnoreCase(const std::string& left, const char* right) {
    if (!right) return false;
    const std::size_t right_length = std::strlen(right);
    if (left.size() != right_length) return false;
    for (std::size_t i = 0u; i < left.size(); ++i) {
        const unsigned char a = static_cast<unsigned char>(left[i]);
        const unsigned char b = static_cast<unsigned char>(right[i]);
        if (std::tolower(a) != std::tolower(b)) return false;
    }
    return true;
}

bool ParseHostPort(const std::string& value, std::string* out_host,
                   std::uint16_t* out_port) {
    if (value.empty() || !out_host || !out_port) return false;
    std::string host;
    std::string port_text;
    if (value[0] == '[') {
        const std::size_t close = value.find(']');
        if (close == std::string::npos) return false;
        host = value.substr(1u, close - 1u);
        if (close + 1u < value.size() && value[close + 1u] == ':') {
            port_text = value.substr(close + 2u);
        }
    } else {
        const std::size_t colon = value.rfind(':');
        if (colon != std::string::npos && value.find(':') == colon) {
            host = value.substr(0u, colon);
            port_text = value.substr(colon + 1u);
        } else {
            host = value;
        }
    }
    if (host.empty()) return false;
    *out_host = host;
    if (!port_text.empty()) {
        const unsigned long port = std::strtoul(port_text.c_str(), nullptr, 10);
        if (port == 0u || port > 65535u) return false;
        *out_port = static_cast<std::uint16_t>(port);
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
    std::uint16_t port = 8443u;
    std::string client_id;
    std::string client_name;
    std::wstring thumbprint;
    std::uint32_t connect_timeout_ms = 10000u;
    std::uint32_t approval_timeout_ms = 65000u;
};

bool ParseQuicSpec(const std::string& spec, QuicSpec* out) {
    if (!out || spec.size() < 3u ||
        _strnicmp(spec.c_str(), "atk", 3u) != 0) {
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
        const std::size_t end =
            comma == std::string::npos ? spec.size() : comma;
        const std::string token = spec.substr(pos, end - pos);
        pos = comma == std::string::npos ? spec.size() : comma + 1u;
        const std::size_t equals = token.find('=');
        if (equals == std::string::npos) continue;
        const std::string key = token.substr(0u, equals);
        const std::string value = token.substr(equals + 1u);
        if (EqualsIgnoreCase(key, "quic")) {
            if (!ParseHostPort(value, &out->host, &out->port)) return false;
        } else if (EqualsIgnoreCase(key, "host")) {
            if (value.empty()) return false;
            out->host = value;
        } else if (EqualsIgnoreCase(key, "port")) {
            const unsigned long port =
                std::strtoul(value.c_str(), nullptr, 10);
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
            const unsigned long ms =
                std::strtoul(value.c_str(), nullptr, 10);
            if (ms > 0u) out->connect_timeout_ms = static_cast<std::uint32_t>(ms);
        } else if (EqualsIgnoreCase(key, "approve_timeout")) {
            const unsigned long ms =
                std::strtoul(value.c_str(), nullptr, 10);
            if (ms > 0u) {
                out->approval_timeout_ms = static_cast<std::uint32_t>(ms);
            }
        }
    }
    return !out->host.empty() && out->port != 0u;
}

void ResetAppliedStateLocked(Runtime& runtime) {
    runtime.input_active = false;
    runtime.applied_hid = HidSettings{};
    runtime.screen_active = false;
    runtime.applied_screen = ScreenSettings{};
    runtime.screen_hwnd = 0u;
    runtime.protect_hooks_active = false;
    runtime.applied_hook_mask = 0u;
    runtime.protect_active = false;
    runtime.applied_protect_flags = 0u;
    runtime.applied_max_xo_pages = 0u;
    runtime.vt_attempted = false;
    runtime.vt_enabled = false;
    runtime.input_mouse_ready.store(false, std::memory_order_release);
    runtime.input_key_ready.store(false, std::memory_order_release);
}

void DisconnectClientLocked(Runtime& runtime) {
    if (runtime.client && runtime.api.disconnect) {
        runtime.api.disconnect(runtime.client);
    }
    runtime.client = nullptr;
    runtime.client_spec.clear();
    runtime.client_local = false;
    runtime.client_vmcall = false;
    runtime.calls = FeatureCalls{};
    ResetAppliedStateLocked(runtime);
}

void MarkConnectionBrokenLocked(Runtime& runtime, const std::string& reason) {
    DisconnectClientLocked(runtime);
    UpdateStatus(runtime, [](Status& status) {
        status.connected = false;
        status.vt_enabled = false;
        status.input_active = false;
        status.screen_active = false;
        status.protect_active = false;
    });
    SetConnectionState(runtime, reason, true);
    SetInputState(runtime, "等待重新连接");
    SetScreenState(runtime, "等待重新连接");
    SetProtectState(runtime, "等待重新连接");
    runtime.reconnect_requested = true;
    runtime.wake.notify_one();
}

bool TryEnableVtLocked(Runtime& runtime, std::string* error) {
    runtime.vt_attempted = true;
    const AtkResult grant = runtime.api.set_permissions(
        runtime.client, kPermLifecycle, 1u);
    if (!ResultOk(grant)) {
        *error = "无法请求 ATKd 授予生命周期权限：" + DescribeResult(grant);
        runtime.vt_enabled = false;
        return false;
    }

    AtkAdminLifecycleResp response{};
    const AtkResult vt = runtime.api.vt_enable(runtime.client, &response);
    runtime.vt_enabled = ResultOk(vt);
    if (!runtime.vt_enabled) {
        *error = "ATKd 启用 VT 失败：" + DescribeResult(vt);
        return false;
    }

    UpdateStatus(runtime, [](Status& status) { status.vt_enabled = true; });
    return true;
}

bool EnsureConnectedLocked(Runtime& runtime, std::string* error) {
    const std::string spec = atk_backend::DeviceSpec();
    if (runtime.client && runtime.client_spec == spec) {
        if (runtime.client_local && !runtime.vt_enabled &&
            runtime.api.vt_enable) {
            std::string vt_error;
            if (TryEnableVtLocked(runtime, &vt_error)) {
                SetConnectionState(
                    runtime,
                    runtime.client_vmcall
                        ? "已连接（VMCALL 直调）"
                        : "已连接（本地管道）");
            } else {
                SetConnectionState(
                    runtime, "已连接，但" + vt_error, true);
            }
        }
        return true;
    }
    DisconnectClientLocked(runtime);

    atk_backend::Mode mode = atk_backend::Mode::Local;
    if (!atk_backend::ClassifyDeviceSpec(spec.c_str(), &mode)) {
        *error = "ATK 设备串无效";
        return false;
    }
    if (mode == atk_backend::Mode::L2) {
        *error = "L2 后端不支持 HID 启用、Screen Guard 与应用保护";
        return false;
    }

    AtkResult result{};
    if (mode == atk_backend::Mode::Local ||
        mode == atk_backend::Mode::Vmcall) {
        AtkConnectOptions options{};
        options.struct_size = sizeof(options);
        options.timeout_ms = 5000u;
        options.pipe_name = L"\\\\.\\pipe\\ATK_Control_v1";
        result = runtime.api.connect(&options, &runtime.client);
    } else {
        QuicSpec quic{};
        if (!ParseQuicSpec(spec, &quic)) {
            *error = "QUIC 设备串解析失败";
            return false;
        }
        AtkQuicConnectOptions options{};
        options.struct_size = sizeof(options);
        options.port = quic.port;
        options.host = quic.host.c_str();
        options.client_id =
            quic.client_id.empty() ? nullptr : quic.client_id.c_str();
        options.client_name =
            quic.client_name.empty() ? nullptr : quic.client_name.c_str();
        options.server_cert_thumbprint =
            quic.thumbprint.empty() ? nullptr : quic.thumbprint.c_str();
        options.requested_perms = kPermRead | kPermWrite | kPermHook;
        options.connect_timeout_ms = quic.connect_timeout_ms;
        options.approval_timeout_ms = quic.approval_timeout_ms;
        result = runtime.api.connect_quic(&options, &runtime.client);
    }
    if (!ResultOk(result) || !runtime.client) {
        if (runtime.client && runtime.api.disconnect) {
            runtime.api.disconnect(runtime.client);
        }
        runtime.client = nullptr;
        *error = "ATK 连接失败：" + DescribeResult(result);
        return false;
    }

    runtime.client_spec = spec;
    runtime.client_vmcall = (mode == atk_backend::Mode::Vmcall);
    runtime.client_local = runtime.client_vmcall ||
                           (mode == atk_backend::Mode::Local);
    SelectFeatureCalls(runtime, mode);
    runtime.vt_attempted = false;
    runtime.vt_enabled = false;

    if (runtime.client_local) {
        const AtkResult grant = runtime.api.set_permissions(
            runtime.client, kPermWrite | kPermHook, 1u);
        if (!ResultOk(grant)) {
            if (runtime.api.disconnect) runtime.api.disconnect(runtime.client);
            runtime.client = nullptr;
            runtime.client_spec.clear();
            *error = "授予 ATK 写/Hook 权限失败：" + DescribeResult(grant);
            return false;
        }
    }

    UpdateStatus(runtime, [](Status& status) {
        status.connected = true;
        status.vt_enabled = false;
    });

    if (runtime.client_local && runtime.api.vt_enable) {
        std::string vt_error;
        if (!TryEnableVtLocked(runtime, &vt_error)) {
            SetConnectionState(runtime, "已连接，但" + vt_error, true);
        }
    }
    UpdateStatus(runtime, [&](Status& status) {
        status.vt_enabled = runtime.vt_enabled;
    });

    if (GetStatus().connection_state.find("已连接") != 0u) {
        SetConnectionState(
            runtime,
            runtime.client_vmcall
                ? "已连接（VMCALL 直调）"
                : (runtime.client_local
                       ? "已连接（本地管道）"
                       : "已连接（QUIC，VT 由远端 ATKd 管理）"));
    }
    return true;
}

AtkInputConfig MakeInputConfig(const HidSettings& settings) {
    AtkInputConfig config{};
    config.flags = BuildInputFlags(settings);
    config.default_max_step_x = settings.max_step_x;
    config.default_max_step_y = settings.max_step_y;
    config.default_mouse_ttl_ms = settings.mouse_ttl_ms;
    config.default_key_ttl_ms = settings.key_ttl_ms;
    config.max_append_per_call = settings.max_append_per_call;
    return config;
}

void UpdateInputStats(Runtime& runtime, const AtkInputStatus& input) {
    UpdateStatus(runtime, [&](Status& status) {
        status.input_mouse_hook_active = input.mouse_hook_active;
        status.input_keyboard_hook_active = input.keyboard_hook_active;
        status.input_mixed_events =
            input.mouse_mixed_events + input.key_mixed_events;
        status.input_dropped_events = input.dropped_events;
    });
}

std::string InputStateText(const AtkInputStatus& input,
                           const HidSettings& injection) {
    std::string text;
    if (injection.enabled) {
        text = Format("已启用：鼠标Hook=%s 键盘Hook=%s 混入=%llu 丢弃=%llu",
                      input.mouse_hook_active ? "开" : "关",
                      input.keyboard_hook_active ? "开" : "关",
                      static_cast<unsigned long long>(
                          input.mouse_mixed_events +
                          input.key_mixed_events),
                      static_cast<unsigned long long>(input.dropped_events));
    } else {
        text = Format("仅监听（HID 注入关闭）：鼠标Hook=%s 键盘Hook=%s",
                      input.mouse_hook_active ? "开" : "关",
                      input.keyboard_hook_active ? "开" : "关");
    }
    const atk_event_bus::Status bus = atk_event_bus::GetStatus();
    text += bus.hub_active ? " 监听=EventHub" : " 监听=等待EventHub";
    return text;
}

enum class StepResult { Ok, Retry, Broken };

bool InputHooksReady(const AtkInputStatus& status,
                     const HidSettings& plan) {
    if (status.enabled == 0u) return false;
    return InputPlanHooksReady(plan, status.mouse_hook_active != 0u,
                               status.keyboard_hook_active != 0u);
}

StepResult DisableHidLocked(Runtime& runtime, const char* action) {
    AtkInputStatus status{};
    const AtkResult disable =
        runtime.calls.input_disable(runtime.client, &status);
    if (IsTransportFailure(disable)) {
        MarkConnectionBrokenLocked(
            runtime, std::string(action) + "时连接中断：" +
                         DescribeResult(disable));
        return StepResult::Broken;
    }
    if (!ResultOk(disable)) {
        ClearInputReady(runtime);
        SetInputState(
            runtime,
            std::string(action) + "失败：" + DescribeResult(disable), true);
        return StepResult::Retry;
    }

    AtkInputStatus cleared{};
    const AtkResult clear =
        runtime.calls.input_clear(runtime.client, kInputClearAll, &cleared);
    UpdateInputStats(runtime, cleared);
    if (IsTransportFailure(clear)) {
        MarkConnectionBrokenLocked(
            runtime, std::string(action) + "时清空队列连接中断：" +
                         DescribeResult(clear));
        return StepResult::Broken;
    }

    runtime.input_active = false;
    runtime.applied_hid = HidSettings{};
    ClearInputReady(runtime);
    if (!ResultOk(clear)) {
        SetInputState(
            runtime,
            std::string(action) + "后队列清空失败：" + DescribeResult(clear),
            true);
        return StepResult::Retry;
    }
    return StepResult::Ok;
}

StepResult ReconcileHidLocked(Runtime& runtime, const HidSettings& plan,
                              const HidSettings& injection) {
    if (!plan.enabled) {
        if (!runtime.input_active) {
            ClearInputReady(runtime);
            SetInputState(runtime, "未启用");
            return StepResult::Ok;
        }
        const StepResult disabled = DisableHidLocked(runtime, "停用 HID");
        if (disabled != StepResult::Ok) return disabled;
        SetInputState(runtime, "未启用");
        return StepResult::Ok;
    }

    AtkInputConfig config = MakeInputConfig(plan);
    if (runtime.input_active && plan != runtime.applied_hid) {
        const StepResult disabled =
            DisableHidLocked(runtime, "更新 HID 配置");
        if (disabled != StepResult::Ok) return disabled;
    }

    if (!runtime.input_active) {
        AtkInputStatus status{};
        const AtkResult enable = runtime.calls.input_enable(
            runtime.client, &config, 0u, 0u, &status);
        if (IsTransportFailure(enable)) {
            MarkConnectionBrokenLocked(
                runtime, "HID 启用失败：" + DescribeResult(enable));
            return StepResult::Broken;
        }
        UpdateInputStats(runtime, status);
        if (!ResultOk(enable)) {
            ClearInputReady(runtime);
            SetInputState(
                runtime, "启用失败：" + DescribeResult(enable), true);
            return StepResult::Retry;
        }
        if (!InputHooksReady(status, plan)) {
            const StepResult cleanup =
                DisableHidLocked(runtime, "HID Hook 未就绪后停用");
            if (cleanup == StepResult::Broken) return cleanup;
            SetInputState(
                runtime,
                Format("HID Hook 未就绪：鼠标=%s 键盘=%s",
                       status.mouse_hook_active ? "开" : "关",
                       status.keyboard_hook_active ? "开" : "关"),
                true);
            return StepResult::Retry;
        }
        runtime.input_active = true;
        runtime.applied_hid = plan;
        SetInputReadyFromStatus(runtime, status, injection);
        SetInputState(runtime, InputStateText(status, injection));
        return StepResult::Ok;
    }

    AtkInputStatus status{};
    const AtkResult query =
        runtime.calls.input_query_status(runtime.client, &status);
    if (IsTransportFailure(query)) {
        MarkConnectionBrokenLocked(
            runtime, "HID 状态查询失败：" + DescribeResult(query));
        return StepResult::Broken;
    }
    if (!ResultOk(query)) {
        ClearInputReady(runtime);
        SetInputState(
            runtime, "状态查询失败：" + DescribeResult(query), true);
        return StepResult::Retry;
    }
    UpdateInputStats(runtime, status);
    if (!InputHooksReady(status, plan)) {
        const StepResult cleanup =
            DisableHidLocked(runtime, "HID Hook 失效后停用");
        if (cleanup == StepResult::Broken) return cleanup;
        SetInputState(
            runtime,
            Format("HID Hook 未就绪：鼠标=%s 键盘=%s",
                   status.mouse_hook_active ? "开" : "关",
                   status.keyboard_hook_active ? "开" : "关"),
            true);
        return StepResult::Retry;
    }
    SetInputReadyFromStatus(runtime, status, injection);
    SetInputState(runtime, InputStateText(status, injection));
    return StepResult::Ok;
}

void UpdateScreenStats(Runtime& runtime,
                       const AtkScreenGuardCtrlResp& response) {
    UpdateStatus(runtime, [&](Status& status) {
        status.screen_blocked_attempts = response.total_blocked_attempts;
    });
}

void QueryScreenSummaryLocked(Runtime& runtime) {
    if (!runtime.calls.screen_guard_query) return;
    AtkScreenGuardSummary summary{};
    summary.struct_size = sizeof(summary);
    const AtkResult result = runtime.calls.screen_guard_query(
        runtime.client, &summary, nullptr, 0u);
    if (!ResultOk(result)) return;
    UpdateStatus(runtime, [&](Status& status) {
        status.screen_blocked_attempts = summary.total_blocked_attempts;
        status.vt_enabled =
            (summary.vt_enabled != 0u) || runtime.vt_enabled;
    });
}

StepResult ReconcileScreenLocked(Runtime& runtime,
                                 const ScreenSettings& desired,
                                 std::uintptr_t hwnd) {
    const std::uint32_t self_pid = GetCurrentProcessId();
    if (!desired.enabled) {
        if (!runtime.screen_active) {
            SetScreenActive(runtime, false);
            SetScreenState(runtime, "未启用");
            runtime.applied_screen = desired;
            runtime.screen_hwnd = 0u;
            return StepResult::Ok;
        }
        AtkScreenGuardCtrlResp response{};
        const AtkResult clear = runtime.calls.screen_clear_windows(
            runtime.client, self_pid, &response);
        if (IsTransportFailure(clear)) {
            MarkConnectionBrokenLocked(
                runtime, "Screen Guard 清理失败：" + DescribeResult(clear));
            return StepResult::Broken;
        }
        if (!ResultOk(clear)) {
            SetScreenState(
                runtime, "停用失败：" + DescribeResult(clear), true);
            return StepResult::Retry;
        }
        UpdateScreenStats(runtime, response);
        runtime.screen_active = false;
        runtime.applied_screen = desired;
        runtime.screen_hwnd = 0u;
        SetScreenActive(runtime, false);
        SetScreenState(runtime, "未启用");
        return StepResult::Ok;
    }

    if (hwnd == 0u) {
        if (runtime.screen_active) {
            AtkScreenGuardCtrlResp response{};
            const AtkResult clear = runtime.calls.screen_clear_windows(
                runtime.client, self_pid, &response);
            if (IsTransportFailure(clear)) {
                MarkConnectionBrokenLocked(
                    runtime,
                    "Screen Guard 清理失败：" + DescribeResult(clear));
                return StepResult::Broken;
            }
            runtime.screen_active = false;
            SetScreenActive(runtime, false);
        }
        SetScreenState(runtime, "等待覆盖层窗口");
        return StepResult::Ok;
    }

    const bool changed = !runtime.screen_active ||
                         runtime.screen_hwnd != hwnd ||
                         desired != runtime.applied_screen;
    if (!changed) return StepResult::Ok;

    if (runtime.screen_active && runtime.screen_hwnd != hwnd) {
        AtkScreenGuardCtrlResp clear_response{};
        const AtkResult clear = runtime.calls.screen_clear_windows(
            runtime.client, self_pid, &clear_response);
        if (IsTransportFailure(clear)) {
            MarkConnectionBrokenLocked(
                runtime, "Screen Guard 清理失败：" + DescribeResult(clear));
            return StepResult::Broken;
        }
        if (!ResultOk(clear)) {
            SetScreenState(
                runtime, "切换窗口时清理失败：" + DescribeResult(clear), true);
            return StepResult::Retry;
        }
        runtime.screen_active = false;
        SetScreenActive(runtime, false);
    }

    AtkScreenProtectParams params{};
    params.struct_size = sizeof(params);
    params.target_pid = self_pid;
    params.process_create_time = 0u;
    params.hwnd = static_cast<std::uint64_t>(hwnd);
    params.session_id = 0u;
    params.required_affinity = atk_features::kWdaExcludeFromCapture;
    params.mpo_mode = desired.mpo_mode;
    params.window_flags = BuildScreenFlags(desired);

    AtkScreenGuardCtrlResp response{};
    const AtkResult protect = runtime.calls.screen_protect_window(
        runtime.client, &params, &response);
    if (IsTransportFailure(protect)) {
        MarkConnectionBrokenLocked(
            runtime, "Screen Guard 保护失败：" + DescribeResult(protect));
        return StepResult::Broken;
    }
    if (!ResultOk(protect)) {
        SetScreenActive(runtime, false);
        SetScreenState(
            runtime, "保护失败：" + DescribeResult(protect), true);
        return StepResult::Retry;
    }

    runtime.screen_active = true;
    runtime.applied_screen = desired;
    runtime.screen_hwnd = hwnd;
    SetScreenActive(runtime, true);
    UpdateScreenStats(runtime, response);
    QueryScreenSummaryLocked(runtime);
    SetScreenState(
        runtime,
        Format("已保护 HWND=0x%llX，拦截尝试=%llu",
               static_cast<unsigned long long>(params.hwnd),
               static_cast<unsigned long long>(
                   response.total_blocked_attempts)));
    return StepResult::Ok;
}

void UpdateProtectStats(Runtime& runtime, const AtkProtectStatus& status) {
    UpdateStatus(runtime, [&](Status& output) {
        output.protect_blocked_open = status.blocked_open_count;
        output.protect_blocked_read = status.blocked_read_count;
        output.protect_blocked_write = status.blocked_write_count;
        output.protect_hidden_queries = status.hidden_query_count;
        output.protect_xo_pages = status.protected_xo_page_count;
    });
}

StepResult ReconcileProtectLocked(Runtime& runtime,
                                  const ProtectSettings& desired) {
    const std::uint32_t self_pid = GetCurrentProcessId();
    if (!desired.enabled) {
        if (!runtime.protect_active && !runtime.protect_hooks_active) {
            SetProtectActive(runtime, false);
            SetProtectState(runtime, "未启用");
            return StepResult::Ok;
        }
        AtkProtectStatus status{};
        const AtkResult clear =
            runtime.calls.protect_clear(runtime.client, &status);
        if (IsTransportFailure(clear)) {
            MarkConnectionBrokenLocked(
                runtime, "应用保护清理失败：" + DescribeResult(clear));
            return StepResult::Broken;
        }
        if (!ResultOk(clear)) {
            SetProtectState(
                runtime, "停用失败：" + DescribeResult(clear), true);
            return StepResult::Retry;
        }
        UpdateProtectStats(runtime, status);
        runtime.protect_active = false;
        runtime.protect_hooks_active = false;
        runtime.applied_hook_mask = 0u;
        runtime.applied_protect_flags = 0u;
        runtime.applied_max_xo_pages = 0u;
        SetProtectActive(runtime, false);
        SetProtectState(runtime, "未启用");
        return StepResult::Ok;
    }

    StepResult outcome = StepResult::Ok;
    const std::uint32_t hook_mask = BuildProtectHookMask(desired);
    if (runtime.protect_hooks_active &&
        runtime.applied_hook_mask != hook_mask) {
        AtkProtectStatus status{};
        const AtkResult disable =
            runtime.calls.protect_disable_hooks(runtime.client, &status);
        if (IsTransportFailure(disable)) {
            MarkConnectionBrokenLocked(
                runtime, "内核 Hook 停用失败：" + DescribeResult(disable));
            return StepResult::Broken;
        }
        if (!ResultOk(disable)) {
            SetProtectState(
                runtime, "内核 Hook 停用失败：" + DescribeResult(disable),
                true);
            return StepResult::Retry;
        }
        runtime.protect_hooks_active = false;
        runtime.applied_hook_mask = 0u;
        UpdateProtectStats(runtime, status);
    }

    if (hook_mask != 0u && !runtime.protect_hooks_active) {
        AtkProtectStatus status{};
        const AtkResult enable = runtime.calls.protect_enable_hooks(
            runtime.client, hook_mask, 0u, 0u, &status);
        if (IsTransportFailure(enable)) {
            MarkConnectionBrokenLocked(
                runtime, "内核 Hook 启用失败：" + DescribeResult(enable));
            return StepResult::Broken;
        }
        if (!ResultOk(enable)) {
            SetProtectState(
                runtime, "内核 Hook 启用失败：" + DescribeResult(enable),
                true);
            outcome = StepResult::Retry;
        } else {
            runtime.protect_hooks_active = true;
            runtime.applied_hook_mask = hook_mask;
            UpdateProtectStats(runtime, status);
        }
    } else if (hook_mask == 0u && runtime.protect_hooks_active) {
        AtkProtectStatus status{};
        const AtkResult disable =
            runtime.calls.protect_disable_hooks(runtime.client, &status);
        if (IsTransportFailure(disable)) {
            MarkConnectionBrokenLocked(
                runtime, "内核 Hook 停用失败：" + DescribeResult(disable));
            return StepResult::Broken;
        }
        if (!ResultOk(disable)) {
            SetProtectState(
                runtime, "内核 Hook 停用失败：" + DescribeResult(disable),
                true);
            return StepResult::Retry;
        }
        runtime.protect_hooks_active = false;
        runtime.applied_hook_mask = 0u;
        UpdateProtectStats(runtime, status);
    }

    const std::uint32_t process_flags = BuildProtectFlags(desired);
    const std::uint32_t max_xo_pages = desired.max_xo_pages;
    const bool process_changed =
        !runtime.protect_active ||
        runtime.applied_protect_flags != process_flags ||
        runtime.applied_max_xo_pages != max_xo_pages;
    if (!process_changed) {
        AtkProtectStatus status{};
        const AtkResult query =
            runtime.calls.protect_query_status(runtime.client, &status);
        if (IsTransportFailure(query)) {
            MarkConnectionBrokenLocked(
                runtime, "应用保护状态查询失败：" + DescribeResult(query));
            return StepResult::Broken;
        }
        if (!ResultOk(query)) {
            SetProtectActive(runtime, false);
            SetProtectState(
                runtime, "状态查询失败：" + DescribeResult(query), true);
            return StepResult::Retry;
        }
        UpdateProtectStats(runtime, status);

        if (status.active_hooks_mask != hook_mask) {
            runtime.protect_hooks_active = status.active_hooks_mask != 0u;
            runtime.applied_hook_mask = status.active_hooks_mask;
            outcome = StepResult::Retry;
        }

        const AtkProtectProcInfo* self_info = nullptr;
        const std::uint32_t process_count =
            (std::min)(status.protected_process_count,
                       static_cast<std::uint32_t>(16u));
        for (std::uint32_t i = 0u; i < process_count; ++i) {
            if (status.processes[i].pid == self_pid) {
                self_info = &status.processes[i];
                break;
            }
        }
        if (!self_info) {
            runtime.protect_active = false;
            runtime.applied_protect_flags = 0u;
            runtime.applied_max_xo_pages = 0u;
            outcome = StepResult::Retry;
        } else {
            runtime.protect_active = true;
            if (self_info->flags != process_flags) {
                runtime.applied_protect_flags = self_info->flags;
                outcome = StepResult::Retry;
            }
        }

        if (outcome == StepResult::Retry) return outcome;
        SetProtectActive(runtime, runtime.protect_active);
        SetProtectState(
            runtime,
            Format("已保护 PID=%u，XO 页=%u，Hook=0x%X", self_pid,
                   status.protected_xo_page_count,
                   runtime.applied_hook_mask));
        return StepResult::Ok;
    }

    if (runtime.protect_active) {
        AtkProtectStatus status{};
        const AtkResult remove =
            runtime.calls.protect_remove_process(runtime.client, self_pid, &status);
        if (IsTransportFailure(remove)) {
            MarkConnectionBrokenLocked(
                runtime, "应用保护移除进程失败：" + DescribeResult(remove));
            return StepResult::Broken;
        }
        if (!ResultOk(remove)) {
            SetProtectState(
                runtime, "更新保护参数时移除进程失败：" + DescribeResult(remove),
                true);
            return StepResult::Retry;
        }
        runtime.protect_active = false;
        SetProtectActive(runtime, false);
        UpdateProtectStats(runtime, status);
    }

    AtkProtectStatus status{};
    const AtkResult add = runtime.calls.protect_add_process(
        runtime.client, self_pid, process_flags, max_xo_pages, &status);
    if (IsTransportFailure(add)) {
        MarkConnectionBrokenLocked(
            runtime, "应用保护注册失败：" + DescribeResult(add));
        return StepResult::Broken;
    }
    if (!ResultOk(add)) {
        SetProtectState(
            runtime, "注册当前进程失败：" + DescribeResult(add), true);
        return StepResult::Retry;
    }

    runtime.protect_active = true;
    runtime.applied_protect_flags = process_flags;
    runtime.applied_max_xo_pages = max_xo_pages;
    SetProtectActive(runtime, true);
    UpdateProtectStats(runtime, status);
    SetProtectState(
        runtime,
        Format("已保护 PID=%u，XO 页=%u，Hook=0x%X", self_pid,
               status.protected_xo_page_count, runtime.applied_hook_mask));
    return outcome;
}

void CleanupLocked(Runtime& runtime) {
    runtime.input_mouse_ready.store(false, std::memory_order_release);
    runtime.input_key_ready.store(false, std::memory_order_release);
    if (!runtime.client && !runtime.calls.protect_clear &&
        !runtime.calls.input_disable &&
        !runtime.calls.screen_clear_windows) {
        ResetAppliedStateLocked(runtime);
        return;
    }

    const std::uint32_t self_pid = GetCurrentProcessId();
    if (runtime.calls.protect_clear &&
        (runtime.protect_active || runtime.protect_hooks_active)) {
        AtkProtectStatus status{};
        (void)runtime.calls.protect_clear(runtime.client, &status);
    }
    if (runtime.calls.input_disable && runtime.input_active) {
        AtkInputStatus status{};
        (void)runtime.calls.input_disable(runtime.client, &status);
        if (runtime.calls.input_clear) {
            (void)runtime.calls.input_clear(runtime.client, kInputClearAll,
                                             &status);
        }
    }
    if (runtime.calls.screen_clear_windows && runtime.screen_active) {
        AtkScreenGuardCtrlResp response{};
        (void)runtime.calls.screen_clear_windows(runtime.client, self_pid,
                                                  &response);
    }
    DisconnectClientLocked(runtime);
}

struct ReconcileOutcome {
    bool retry = false;
};

ReconcileOutcome Reconcile(Runtime& runtime) {
    Settings desired{};
    std::uintptr_t hwnd = 0u;
    {
        std::lock_guard<std::mutex> lock(runtime.state_mutex);
        desired = runtime.desired;
        hwnd = runtime.overlay_hwnd;
    }

    const bool listen_supported =
        mem::UseAtk() && atk_event_bus::IsBackendSupported();
    const bool any_requested =
        mem::UseAtk() &&
        (desired.hid.enabled || desired.screen.enabled ||
         desired.protect.enabled || listen_supported);
    if (!any_requested) {
        std::lock_guard<std::mutex> api_lock(runtime.api_mutex);
        CleanupLocked(runtime);
        UpdateStatus(runtime, [](Status& status) {
            status.connected = false;
            status.vt_enabled = false;
            status.input_active = false;
            status.screen_active = false;
            status.protect_active = false;
        });
        SetConnectionState(runtime, "未连接（安全能力未启用）");
        SetInputState(runtime, "未启用");
        SetScreenState(runtime, "未启用");
        SetProtectState(runtime, "未启用");
        return ReconcileOutcome{false};
    }

    if (!mem::UseAtk()) {
        SetConnectionState(runtime, "当前不是 ATK 后端", true);
        return ReconcileOutcome{false};
    }
    atk_backend::Mode mode = atk_backend::Mode::Local;
    if (!atk_backend::ClassifyDeviceSpec(atk_backend::DeviceSpec().c_str(),
                                         &mode)) {
        SetConnectionState(runtime, "ATK 设备串无效", true);
        return ReconcileOutcome{false};
    }
    if (mode == atk_backend::Mode::L2) {
        SetConnectionState(
            runtime, "L2 后端不支持 HID 启用、Screen Guard 与应用保护", true);
        SetInputState(runtime, "L2 不支持");
        SetScreenState(runtime, "L2 不支持");
        SetProtectState(runtime, "L2 不支持");
        return ReconcileOutcome{false};
    }
    const bool listen_required =
        mode == atk_backend::Mode::Local ||
        mode == atk_backend::Mode::Vmcall;

    std::lock_guard<std::mutex> api_lock(runtime.api_mutex);
    if (!LoadApiLocked(runtime)) {
        return ReconcileOutcome{false};
    }

    bool need_retry = false;
    const bool direct_vmexit = mode == atk_backend::Mode::Vmcall;
    const bool input_available = direct_vmexit || runtime.api.input_ok;
    const bool screen_available = direct_vmexit || runtime.api.screen_ok;
    const bool protect_available = direct_vmexit || runtime.api.protect_ok;
    const bool want_input = desired.hid.enabled || listen_required;
    const bool can_hid = want_input && input_available;
    const bool can_screen = desired.screen.enabled && screen_available;
    const bool can_protect =
        desired.protect.enabled && protect_available;
    if (desired.hid.enabled && !input_available) {
        SetInputState(runtime, "ATK.dll 缺少最新 HID API", true);
        need_retry = true;
    }
    if (desired.screen.enabled && !screen_available) {
        SetScreenState(runtime, "ATK.dll 缺少最新 Screen Guard API", true);
        need_retry = true;
    }
    if (desired.protect.enabled && !protect_available) {
        SetProtectState(runtime, "ATK.dll 缺少最新应用保护 API", true);
        need_retry = true;
    }
    if (!can_hid && !can_screen && !can_protect) {
        return ReconcileOutcome{need_retry};
    }

    std::string connection_error;
    if (!EnsureConnectedLocked(runtime, &connection_error)) {
        SetConnectionState(runtime, connection_error, true);
        SetInputState(runtime, can_hid ? "等待连接" : "未启用");
        SetScreenState(runtime, can_screen ? "等待连接" : "未启用");
        SetProtectState(runtime, can_protect ? "等待连接" : "未启用");
        return ReconcileOutcome{true};
    }

    const bool screen_will_register =
        can_screen && hwnd != 0u &&
        (!runtime.screen_active || runtime.screen_hwnd != hwnd ||
         desired.screen != runtime.applied_screen);
    if (screen_will_register && runtime.protect_active) {
        AtkProtectStatus status{};
        const AtkResult clear =
            runtime.calls.protect_clear(runtime.client, &status);
        if (IsTransportFailure(clear)) {
            MarkConnectionBrokenLocked(
                runtime,
                "为更新 Screen Guard 清理应用保护失败：" +
                    DescribeResult(clear));
            return ReconcileOutcome{true};
        }
        if (ResultOk(clear)) {
            runtime.protect_active = false;
            runtime.protect_hooks_active = false;
            runtime.applied_hook_mask = 0u;
            runtime.applied_protect_flags = 0u;
            runtime.applied_max_xo_pages = 0u;
            SetProtectActive(runtime, false);
            UpdateProtectStats(runtime, status);
        } else {
            SetProtectState(
                runtime,
                "暂时无法更新 Screen Guard：" + DescribeResult(clear), true);
            need_retry = true;
        }
    }

    const HidSettings input_plan =
        can_hid ? BuildInputPlan(desired.hid, listen_required)
                : HidSettings{};
    const StepResult hid = can_hid
        ? ReconcileHidLocked(runtime, input_plan, desired.hid)
        : StepResult::Ok;
    if (!can_hid) {
        if (runtime.input_active) {
            const StepResult off =
                ReconcileHidLocked(runtime, HidSettings{}, HidSettings{});
            if (off == StepResult::Broken) return ReconcileOutcome{true};
            if (off == StepResult::Retry) need_retry = true;
        } else {
            ClearInputReady(runtime);
            SetInputState(runtime, "未启用");
        }
    } else if (hid != StepResult::Ok) {
        need_retry = true;
    }

    const StepResult screen =
        can_screen ? ReconcileScreenLocked(runtime, desired.screen, hwnd)
                   : StepResult::Ok;
    if (!can_screen) {
        if (runtime.screen_active) {
            ScreenSettings off{};
            const StepResult cleared =
                ReconcileScreenLocked(runtime, off, 0u);
            if (cleared == StepResult::Broken) return ReconcileOutcome{true};
            if (cleared == StepResult::Retry) need_retry = true;
        } else {
            SetScreenActive(runtime, false);
            SetScreenState(runtime, "未启用");
        }
    } else if (screen != StepResult::Ok) {
        need_retry = true;
    }

    const StepResult protect =
        can_protect ? ReconcileProtectLocked(runtime, desired.protect)
                    : StepResult::Ok;
    if (!can_protect) {
        if (runtime.protect_active || runtime.protect_hooks_active) {
            ProtectSettings off{};
            const StepResult cleared =
                ReconcileProtectLocked(runtime, off);
            if (cleared == StepResult::Broken) return ReconcileOutcome{true};
            if (cleared == StepResult::Retry) need_retry = true;
        } else {
            SetProtectActive(runtime, false);
            SetProtectState(runtime, "未启用");
        }
    } else if (protect != StepResult::Ok) {
        need_retry = true;
    }

    return ReconcileOutcome{need_retry};
}

void WorkerMain(Runtime& runtime) {
    for (;;) {
        std::uint64_t observed_generation = 0u;
        {
            std::unique_lock<std::mutex> lock(runtime.state_mutex);
            for (;;) {
                if (runtime.stop_requested) break;
                if (runtime.reconnect_requested ||
                    runtime.generation != runtime.reconciled_generation) {
                    break;
                }
                if (!runtime.retry_pending) {
                    runtime.wake.wait(lock, [&]() {
                        return runtime.stop_requested ||
                               runtime.reconnect_requested ||
                               runtime.generation !=
                                   runtime.reconciled_generation ||
                               runtime.retry_pending;
                    });
                    continue;
                }
                if (Clock::now() >= runtime.next_retry) break;
                runtime.wake.wait_until(lock, runtime.next_retry, [&]() {
                    return runtime.stop_requested ||
                           runtime.reconnect_requested ||
                           runtime.generation != runtime.reconciled_generation;
                });
            }
            if (runtime.stop_requested) break;
            observed_generation = runtime.generation;
        }

        const ReconcileOutcome outcome = Reconcile(runtime);
        {
            std::lock_guard<std::mutex> lock(runtime.state_mutex);
            runtime.reconciled_generation = observed_generation;
            runtime.retry_pending = outcome.retry;
            runtime.reconnect_requested = false;
            runtime.next_retry = Clock::now() + std::chrono::seconds(5);
        }
    }

    {
        std::lock_guard<std::mutex> api_lock(runtime.api_mutex);
        CleanupLocked(runtime);
    }
    UpdateStatus(runtime, [](Status& status) {
        status.connected = false;
        status.vt_enabled = false;
        status.input_active = false;
        status.screen_active = false;
        status.protect_active = false;
    });
    SetConnectionState(runtime, "已停止");
    SetInputState(runtime, "已停止");
    SetScreenState(runtime, "已停止");
    SetProtectState(runtime, "已停止");
}

bool SubmitEvent(Runtime& runtime, const AtkInputEvent& event) noexcept {
    const std::atomic<bool>& ready =
        event.kind == kInputKindKeyboard ? runtime.input_key_ready
                                         : runtime.input_mouse_ready;
    if (!ready.load(std::memory_order_acquire)) return false;
    try {
        // 不能使用 try_to_lock：协调线程短暂持锁时静默丢弃事件会让
        // 自瞄位移抖动，更会让按键释放丢失导致游戏侧卡键。
        std::lock_guard<std::mutex> api_lock(runtime.api_mutex);
        if (!ready.load(std::memory_order_acquire) || !runtime.client ||
            !runtime.input_active || !runtime.calls.input_submit) {
            return false;
        }
        std::uint32_t accepted = 0u;
        std::uint32_t rejected = 0u;
        const AtkResult result = runtime.calls.input_submit(
            runtime.client, 1u, &event, &accepted, &rejected);
        if (ResultOk(result)) return accepted > 0u;
        if (IsTransportFailure(result)) {
            MarkConnectionBrokenLocked(
                runtime, "HID 事件提交失败：" + DescribeResult(result));
        }
        return false;
    } catch (...) {
        return false;
    }
}

}  // namespace

namespace atk_features {

void Start() {
    Runtime& runtime = R();
    std::lock_guard<std::mutex> lock(runtime.state_mutex);
    if (runtime.running) return;
    runtime.stop_requested = false;
    runtime.retry_pending = false;
    runtime.reconnect_requested = false;
    runtime.reconciled_generation = UINT64_MAX;
    runtime.running = true;
    runtime.worker = std::thread([&runtime]() { WorkerMain(runtime); });
}

void Stop() {
    Runtime& runtime = R();
    std::thread worker;
    {
        std::lock_guard<std::mutex> lock(runtime.state_mutex);
        if (!runtime.running) return;
        runtime.stop_requested = true;
        runtime.input_mouse_ready.store(false, std::memory_order_release);
        runtime.input_key_ready.store(false, std::memory_order_release);
        worker = std::move(runtime.worker);
    }
    runtime.wake.notify_all();
    if (worker.joinable()) worker.join();
    {
        std::lock_guard<std::mutex> lock(runtime.state_mutex);
        runtime.running = false;
    }
}

void Configure(const Settings& settings) {
    Settings normalized = settings;
    NormalizeSettings(&normalized);
    Runtime& runtime = R();
    {
        std::lock_guard<std::mutex> lock(runtime.state_mutex);
        if (normalized == runtime.desired) return;
        runtime.desired = normalized;
        ++runtime.generation;
        runtime.retry_pending = false;
    }
    runtime.wake.notify_one();
}

void SetOverlayWindow(void* hwnd) {
    Runtime& runtime = R();
    const std::uintptr_t value = reinterpret_cast<std::uintptr_t>(hwnd);
    {
        std::lock_guard<std::mutex> lock(runtime.state_mutex);
        if (runtime.overlay_hwnd == value) return;
        runtime.overlay_hwnd = value;
        ++runtime.generation;
        runtime.retry_pending = false;
    }
    runtime.wake.notify_one();
}

Status GetStatus() {
    Runtime& runtime = R();
    Status status{};
    {
        std::lock_guard<std::mutex> lock(runtime.state_mutex);
        status = runtime.status;
    }
    const atk_event_bus::Status bus = atk_event_bus::GetStatus();
    status.event_bus_active = bus.hub_active;
    status.event_bus_input_events = bus.input_events;
    status.event_bus_capture_events = bus.capture_events;
    status.event_bus_probe_events = bus.probe_events;
    status.event_bus_dropped_events = bus.dropped_events;
    status.event_bus_state = bus.state;
    return status;
}

bool InputReady() noexcept {
    return R().input_mouse_ready.load(std::memory_order_acquire);
}

bool MouseMove(int delta_x, int delta_y) noexcept {
    AtkInputEvent event{};
    event.kind = kInputKindMouse;
    event.flags = kInputEvtResetSmooth;
    event.delta_x = std::clamp(delta_x, -1000000, 1000000);
    event.delta_y = std::clamp(delta_y, -1000000, 1000000);
    return SubmitEvent(R(), event);
}

bool MouseButton(std::uint16_t button_flags, std::int16_t button_data,
                 std::uint32_t ttl_ms) noexcept {
    AtkInputEvent event{};
    event.kind = kInputKindMouse;
    event.flags = kInputEvtResetSmooth;
    event.button_flags = button_flags;
    event.button_data = button_data;
    // 释放事件不能因 TTL 过期被丢弃，否则游戏侧按键会保持按下状态。
    event.ttl_ms =
        (ttl_ms == 0u && (button_flags & kMouseReleaseMask) != 0u)
            ? kInputTtlInfinite
            : ttl_ms;
    return SubmitEvent(R(), event);
}

bool KeyEvent(std::uint16_t make_code, std::uint16_t key_flags,
              std::uint32_t ttl_ms) noexcept {
    AtkInputEvent event{};
    event.kind = kInputKindKeyboard;
    event.make_code = make_code;
    event.key_flags = key_flags;
    event.ttl_ms = (ttl_ms == 0u && (key_flags & kKeyReleaseFlag) != 0u)
                       ? kInputTtlInfinite
                       : ttl_ms;
    return SubmitEvent(R(), event);
}

}  // namespace atk_features
