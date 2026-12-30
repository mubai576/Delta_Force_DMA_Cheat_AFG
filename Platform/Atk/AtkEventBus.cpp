#include "AtkEventBus.h"

#include "AtkFeatureWire.h"
#include "AtkVmExitClient.h"
#include "../../Function/Logger.h"
#include "../../Memory/AtkBackend.h"

#include <Windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>

namespace {

using namespace atk_event_bus;
using atk_feature::AtkClient;
using atk_feature::AtkConnectOptions;
using atk_feature::AtkResult;

constexpr std::uint32_t kTransportOk = 0u;
constexpr std::uint32_t kTransportDisconnected = 3u;
constexpr std::uint32_t kTransportAuthFailed = 12u;
constexpr std::uint32_t kSubscribeMask =
    kEventMaskInput | kEventMaskCapture | kEventMaskProbe;

struct Api {
    HMODULE module = nullptr;
    bool load_attempted = false;
    bool hub_ready = false;

    using PfnConnect = AtkResult(__stdcall*)(
        const AtkConnectOptions*, AtkClient*);
    using PfnDisconnect = void(__stdcall*)(AtkClient);
    using PfnHubCreate = AtkResult(__stdcall*)(
        AtkClient,
        std::uint32_t,
        std::uint32_t,
        const EventBusInputWatch*,
        AtkEventHub*);
    using PfnHubDestroy = void(__stdcall*)(AtkEventHub);
    using PfnHubSubscribe = AtkResult(__stdcall*)(
        AtkEventHub,
        std::uint32_t,
        EventCallback,
        void*,
        std::uint32_t*);
    using PfnHubSetDropped = AtkResult(__stdcall*)(
        AtkEventHub,
        DroppedCallback,
        void*);
    using PfnHubPump = AtkResult(__stdcall*)(
        AtkEventHub,
        std::uint32_t,
        std::uint32_t*);
    using PfnHubReadInputState = AtkResult(__stdcall*)(
        AtkEventHub,
        InputListenState*);

    PfnConnect connect = nullptr;
    PfnDisconnect disconnect = nullptr;
    PfnHubCreate hub_create = nullptr;
    PfnHubDestroy hub_destroy = nullptr;
    PfnHubSubscribe hub_subscribe = nullptr;
    PfnHubSetDropped hub_set_dropped = nullptr;
    PfnHubPump hub_pump = nullptr;
    PfnHubReadInputState hub_read_input_state = nullptr;
};

Api g_api;
std::mutex g_api_mutex;

template <typename T>
T Resolve(HMODULE module, const char* name) {
    return reinterpret_cast<T>(
        reinterpret_cast<void*>(GetProcAddress(module, name)));
}

bool ResultOk(const AtkResult& result) noexcept {
    return result.transport_error == kTransportOk &&
           result.wire_status == 0u &&
           result.kernel_ntstatus == 0;
}

bool IsTransportReset(const AtkResult& result) noexcept {
    return result.transport_error == kTransportDisconnected ||
           result.transport_error == kTransportAuthFailed;
}

std::string DescribeResult(const AtkResult& result) {
    char buffer[160]{};
    std::snprintf(
        buffer,
        sizeof(buffer),
        "transport=%u wire=0x%08X kernel=0x%08X win32=%u",
        result.transport_error,
        result.wire_status,
        static_cast<std::uint32_t>(result.kernel_ntstatus),
        result.win32_error);
    return buffer;
}

bool LoadApi() {
    std::lock_guard<std::mutex> lock(g_api_mutex);
    if (g_api.load_attempted) return g_api.hub_ready;
    g_api.load_attempted = true;

    HMODULE module = GetModuleHandleW(L"ATK.dll");
    if (!module) module = LoadLibraryW(L"ATK.dll");
    if (!module) return false;
    g_api.module = module;

    g_api.connect = Resolve<Api::PfnConnect>(module, "ATKConnect");
    g_api.disconnect =
        Resolve<Api::PfnDisconnect>(module, "ATKDisconnect");
    g_api.hub_create =
        Resolve<Api::PfnHubCreate>(module, "ATKEventHubCreate");
    g_api.hub_destroy =
        Resolve<Api::PfnHubDestroy>(module, "ATKEventHubDestroy");
    g_api.hub_subscribe =
        Resolve<Api::PfnHubSubscribe>(module, "ATKEventHubSubscribe");
    g_api.hub_set_dropped =
        Resolve<Api::PfnHubSetDropped>(module, "ATKEventHubSetDroppedCallback");
    g_api.hub_pump =
        Resolve<Api::PfnHubPump>(module, "ATKEventHubPump");
    g_api.hub_read_input_state =
        Resolve<Api::PfnHubReadInputState>(module, "ATKEventHubReadInputState");

    g_api.hub_ready =
        g_api.hub_create && g_api.hub_destroy && g_api.hub_subscribe &&
        g_api.hub_pump && g_api.hub_read_input_state;
    return g_api.hub_ready;
}

std::atomic<std::uint64_t> g_input_events{0u};
std::atomic<std::uint64_t> g_capture_events{0u};
std::atomic<std::uint64_t> g_probe_events{0u};
std::atomic<std::uint64_t> g_dropped_events{0u};
std::mutex g_probe_mutex;
std::condition_variable g_probe_cv;

struct ChannelNotifier {
    ChannelNotification callback = nullptr;
    void* context = nullptr;
};

std::mutex g_notify_mutex;
std::array<ChannelNotifier, 7> g_notifiers{};

std::uint64_t ProbeGeneration() noexcept {
    return g_probe_events.load(std::memory_order_acquire);
}

void NotifyChannel(std::uint16_t channel) {
    if (channel >= g_notifiers.size()) return;
    ChannelNotifier notifier{};
    {
        std::lock_guard<std::mutex> lock(g_notify_mutex);
        notifier = g_notifiers[channel];
    }
    if (notifier.callback) {
        notifier.callback(notifier.context);
    }
}

void __stdcall OnEventRecord(
    const EventBusRecord* record,
    void*) {
    if (!record) return;
    switch (record->channel) {
        case kEventChannelInput:
            g_input_events.fetch_add(1u, std::memory_order_relaxed);
            break;
        case kEventChannelCapture:
            g_capture_events.fetch_add(1u, std::memory_order_relaxed);
            NotifyChannel(kEventChannelCapture);
            break;
        case kEventChannelProbe:
            {
                std::lock_guard<std::mutex> lock(g_probe_mutex);
                g_probe_events.fetch_add(1u, std::memory_order_release);
            }
            g_probe_cv.notify_all();
            NotifyChannel(kEventChannelProbe);
            break;
        default:
            break;
    }
}

void __stdcall OnRingDropped(
    std::uint32_t,
    std::uint64_t dropped_count,
    void*) {
    g_dropped_events.fetch_add(
        dropped_count,
        std::memory_order_relaxed);
}

enum class ConnectionKind {
    None,
    Vmcall,
    Local,
};

struct ClientSession {
    AtkClient client = nullptr;
    ConnectionKind kind = ConnectionKind::None;
    atk_vmexit::ClientLease vmcall_lease;
    Api::PfnDisconnect disconnect = nullptr;

    ~ClientSession() {
        if (!client) return;
        if (kind == ConnectionKind::Vmcall) {
            vmcall_lease.owner.reset();
            vmcall_lease.client = nullptr;
        } else if (disconnect) {
            disconnect(client);
        }
        client = nullptr;
    }
};

struct HubSession {
    std::shared_ptr<ClientSession> client;
    AtkEventHub hub = nullptr;

    ~HubSession() {
        if (hub && g_api.hub_destroy) {
            g_api.hub_destroy(hub);
            hub = nullptr;
        }
    }
};

std::mutex g_session_mutex;
std::shared_ptr<HubSession> g_session;

std::shared_ptr<HubSession> SnapshotHub() {
    std::lock_guard<std::mutex> lock(g_session_mutex);
    return g_session;
}

std::mutex g_state_mutex;
std::string g_state_text = "未启动";
bool g_connected = false;

void SetState(const char* text, bool warning = false) {
    if (!text) return;
    bool changed = false;
    std::string copy(text);
    {
        std::lock_guard<std::mutex> lock(g_state_mutex);
        if (g_state_text != copy) {
            g_state_text = copy;
            changed = true;
        }
    }
    if (!changed) return;
    if (warning) {
        LOG_WARN("ATK事件", "%s", text);
    } else {
        LOG_INFO("ATK事件", "%s", text);
    }
}

std::atomic<bool> g_stop{false};
std::mutex g_stop_mutex;
std::condition_variable g_stop_cv;

void WaitRetry(std::uint32_t milliseconds) {
    std::unique_lock<std::mutex> lock(g_stop_mutex);
    g_stop_cv.wait_for(
        lock,
        std::chrono::milliseconds(milliseconds),
        []() { return g_stop.load(std::memory_order_acquire); });
}

std::shared_ptr<ClientSession> ConnectClient(
    std::string* error) {
    if (!LoadApi()) {
        if (error) *error = "ATK.dll 缺少 EventHub 导出，请同步最新运行库";
        return nullptr;
    }

    atk_backend::Mode mode = atk_backend::Mode::Local;
    const std::string& spec = atk_backend::DeviceSpec();
    if (!atk_backend::ClassifyDeviceSpec(spec.c_str(), &mode)) {
        if (error) *error = "ATK 设备串无效";
        return nullptr;
    }
    if (mode == atk_backend::Mode::L2) {
        if (error) {
            *error = "L2 模式不支持共享视图事件总线，捕获继续使用轮询";
        }
        return nullptr;
    }
    if (mode == atk_backend::Mode::Quic) {
        if (error) {
            *error = "QUIC 模式禁止 R3 事件总线视图，捕获继续使用轮询";
        }
        return nullptr;
    }

    auto session = std::make_shared<ClientSession>();
    if (mode == atk_backend::Mode::Vmcall) {
        AtkResult failure{};
        if (!atk_vmexit::AcquireClientLease(
                &session->vmcall_lease, &failure)) {
            if (error) {
                *error = "VMCALL 事件客户端连接失败：" +
                         DescribeResult(failure);
            }
            return nullptr;
        }
        session->client = session->vmcall_lease.client;
        session->kind = ConnectionKind::Vmcall;
        return session;
    }

    if (!g_api.connect || !g_api.disconnect) {
        if (error) {
            *error = "ATK.dll 缺少本地连接导出，请同步最新运行库";
        }
        return nullptr;
    }
    AtkConnectOptions options{};
    options.struct_size = sizeof(options);
    options.timeout_ms = 5000u;
    options.pipe_name = L"\\\\.\\pipe\\ATK_Control_v1";
    AtkClient client = nullptr;
    const AtkResult connected = g_api.connect(&options, &client);
    if (!ResultOk(connected) || !client) {
        if (error) {
            *error = "本地事件客户端连接失败：" + DescribeResult(connected);
        }
        return nullptr;
    }
    session->client = client;
    session->kind = ConnectionKind::Local;
    session->disconnect = g_api.disconnect;
    return session;
}

EventBusInputWatch MakeInputWatch() {
    EventBusInputWatch watch{};
    watch.struct_size = sizeof(watch);
    watch.watch_flags = kInputWatchKeyMask | kInputWatchMouseMask;
    watch.notify_mouse_mask = kMouseStateAll;
    for (std::uint64_t& mask : watch.notify_key_mask) {
        mask = UINT64_MAX;
    }
    return watch;
}

std::shared_ptr<HubSession> CreateHub(
    const std::shared_ptr<ClientSession>& client,
    AtkResult* out_failure,
    std::string* out_error) {
    if (!client || !client->client) {
        if (out_error) *out_error = "事件客户端未连接";
        return nullptr;
    }
    EventBusInputWatch watch = MakeInputWatch();
    AtkEventHub hub = nullptr;
    AtkResult result = g_api.hub_create(
        client->client,
        kHubFlagManualPump,
        kSubscribeMask,
        &watch,
        &hub);
    if (out_failure) *out_failure = result;
    if (!ResultOk(result) || !hub) {
        if (out_error) {
            *out_error = "EventHub 注册失败：" + DescribeResult(result);
        }
        return nullptr;
    }

    std::uint32_t subscription = 0u;
    result = g_api.hub_subscribe(
        hub,
        kSubscribeMask,
        &OnEventRecord,
        nullptr,
        &subscription);
    if (!ResultOk(result)) {
        g_api.hub_destroy(hub);
        if (out_failure) *out_failure = result;
        if (out_error) {
            *out_error = "EventHub 订阅失败：" + DescribeResult(result);
        }
        return nullptr;
    }
    if (g_api.hub_set_dropped) {
        (void)g_api.hub_set_dropped(hub, &OnRingDropped, nullptr);
    }

    auto session = std::make_shared<HubSession>();
    session->client = client;
    session->hub = hub;
    return session;
}

void WorkerMain() {
    SetState("事件总线连接中");
    while (!g_stop.load(std::memory_order_acquire)) {
        std::string error;
        auto client = ConnectClient(&error);
        if (g_stop.load(std::memory_order_acquire)) break;
        if (!client) {
            {
                std::lock_guard<std::mutex> lock(g_state_mutex);
                g_connected = false;
            }
            SetState(error.c_str(), true);
            WaitRetry(5000u);
            continue;
        }
        {
            std::lock_guard<std::mutex> lock(g_state_mutex);
            g_connected = true;
        }

        AtkResult failure{};
        auto hub = CreateHub(client, &failure, &error);
        if (!hub) {
            if (g_stop.load(std::memory_order_acquire)) break;
            SetState(error.c_str(), true);
            client.reset();
            if (IsTransportReset(failure) && g_api.module) {
                atk_vmexit::InvalidateAuthTokenCache();
            }
            WaitRetry(5000u);
            continue;
        }

        {
            std::lock_guard<std::mutex> lock(g_session_mutex);
            g_session = hub;
        }
        SetState(
            client->kind == ConnectionKind::Vmcall
                ? "环形事件总线已连接（VMCALL 直通，HID 监听 + 捕获/探针通知）"
                : "环形事件总线已连接（本地，HID 监听 + 捕获/探针通知）");

        while (!g_stop.load(std::memory_order_acquire)) {
            std::uint32_t dispatched = 0u;
            const AtkResult pumped =
                g_api.hub_pump(hub->hub, 100u, &dispatched);
            if (!ResultOk(pumped)) break;
        }

        {
            std::lock_guard<std::mutex> lock(g_session_mutex);
            if (g_session == hub) g_session.reset();
        }
        {
            std::lock_guard<std::mutex> lock(g_state_mutex);
            g_connected = false;
        }
        hub.reset();
        client.reset();
        if (!g_stop.load(std::memory_order_acquire)) {
            SetState("环形事件总线绑定已失效，2 秒后重新注册", true);
            WaitRetry(2000u);
        }
    }

    {
        std::lock_guard<std::mutex> lock(g_session_mutex);
        g_session.reset();
    }
    {
        std::lock_guard<std::mutex> lock(g_state_mutex);
        g_connected = false;
    }
    SetState("已停止");
}

std::mutex g_worker_mutex;
std::thread g_worker;

struct WorkerGuard {
    ~WorkerGuard() {
        atk_event_bus::Stop();
    }
};

WorkerGuard g_worker_guard;

VirtualKeyBinding BindingForVirtualKey(std::uint32_t vk) {
    static const std::array<VirtualKeyBinding, 256> bindings = []() {
        std::array<VirtualKeyBinding, 256> table{};
        for (std::uint32_t value = 1u; value < table.size(); ++value) {
            table[value] = ResolveVirtualKey(
                value,
                [](std::uint32_t mapped_vk) -> std::uint32_t {
                    return MapVirtualKeyW(
                        static_cast<UINT>(mapped_vk),
                        MAPVK_VK_TO_VSC_EX);
                });
        }
        return table;
    }();
    return bindings[vk];
}

}  // namespace

namespace atk_event_bus {

void Start() {
    std::lock_guard<std::mutex> lock(g_worker_mutex);
    if (g_worker.joinable()) return;
    if (!IsBackendSupported()) {
        SetState("当前 ATK 模式不提供 R3 共享视图事件总线");
        return;
    }
    g_stop.store(false, std::memory_order_release);
    g_input_events.store(0u, std::memory_order_relaxed);
    g_capture_events.store(0u, std::memory_order_relaxed);
    g_probe_events.store(0u, std::memory_order_release);
    g_dropped_events.store(0u, std::memory_order_relaxed);
    try {
        g_worker = std::thread(WorkerMain);
    } catch (...) {
        SetState("无法创建 EventHub 工作线程", true);
    }
}

void Stop() {
    std::thread worker;
    {
        std::lock_guard<std::mutex> lock(g_worker_mutex);
        if (!g_worker.joinable()) return;
        g_stop.store(true, std::memory_order_release);
        worker = std::move(g_worker);
    }
    g_stop_cv.notify_all();
    g_probe_cv.notify_all();
    if (worker.joinable()) worker.join();
}

Status GetStatus() {
    Status status{};
    {
        std::lock_guard<std::mutex> lock(g_api_mutex);
        status.api_loaded = g_api.module != nullptr;
    }
    {
        std::lock_guard<std::mutex> lock(g_state_mutex);
        status.connected = g_connected;
        status.state = g_state_text;
    }
    status.hub_active = SnapshotHub() != nullptr;
    status.input_events =
        g_input_events.load(std::memory_order_relaxed);
    status.capture_events =
        g_capture_events.load(std::memory_order_relaxed);
    status.probe_events =
        g_probe_events.load(std::memory_order_acquire);
    status.dropped_events =
        g_dropped_events.load(std::memory_order_relaxed);
    return status;
}

bool IsBackendSupported() noexcept {
    atk_backend::Mode mode = atk_backend::Mode::Local;
    if (!atk_backend::ClassifyDeviceSpec(
            atk_backend::DeviceSpec().c_str(), &mode)) {
        return false;
    }
    return mode == atk_backend::Mode::Local ||
           mode == atk_backend::Mode::Vmcall;
}

bool AreInputNotificationsActive() noexcept {
    return SnapshotHub() != nullptr;
}

bool ReadInputState(InputListenState* out_state) noexcept {
    if (!out_state) return false;
    auto session = SnapshotHub();
    if (!session || !g_api.hub_read_input_state) return false;
    InputListenState state{};
    const AtkResult result =
        g_api.hub_read_input_state(session->hub, &state);
    if (!ResultOk(result)) return false;
    *out_state = state;
    return true;
}

bool IsVirtualKeyDown(std::uint32_t virtual_key) noexcept {
    if (virtual_key == 0u || virtual_key >= 256u) return false;
    InputListenState state{};
    if (!ReadInputState(&state)) return false;
    return IsPressed(state, BindingForVirtualKey(virtual_key));
}

std::uint64_t ProbeGeneration() noexcept {
    return g_probe_events.load(std::memory_order_acquire);
}

bool WaitForProbeEvent(std::uint64_t* observed_generation,
                       std::uint32_t timeout_ms) noexcept {
    if (!observed_generation || !AreInputNotificationsActive()) return false;
    std::unique_lock<std::mutex> lock(g_probe_mutex);
    const std::uint64_t target = *observed_generation;
    const auto changed = [target]() {
        return g_probe_events.load(std::memory_order_acquire) != target;
    };
    if (!changed()) {
        (void)g_probe_cv.wait_for(
            lock,
            std::chrono::milliseconds(timeout_ms),
            [&]() {
                return g_stop.load(std::memory_order_acquire) || changed();
            });
    }
    const std::uint64_t current =
        g_probe_events.load(std::memory_order_acquire);
    if (current == target) return false;
    *observed_generation = current;
    return true;
}

bool SetChannelNotification(std::uint16_t channel,
                            ChannelNotification callback,
                            void* context) noexcept {
    if (channel >= g_notifiers.size() || !callback) return false;
    std::lock_guard<std::mutex> lock(g_notify_mutex);
    g_notifiers[channel].callback = callback;
    g_notifiers[channel].context = context;
    return true;
}

bool ClearChannelNotification(std::uint16_t channel,
                              ChannelNotification callback,
                              void* context) noexcept {
    if (channel >= g_notifiers.size()) return false;
    std::lock_guard<std::mutex> lock(g_notify_mutex);
    ChannelNotifier& entry = g_notifiers[channel];
    if (entry.callback != callback ||
        (callback && entry.context != context)) {
        return false;
    }
    entry = ChannelNotifier{};
    return true;
}

}  // namespace atk_event_bus
