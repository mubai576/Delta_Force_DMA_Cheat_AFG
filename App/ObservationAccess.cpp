#include "ObservationAccess.h"
#include "ObservationRuntime.h"

#include <atomic>

namespace {

// 跨采集线程与消费者共享的唯一运行时入口。
// acquire/release 配对保证读到指针后，其内部发布状态对当前线程可见。
std::atomic<afg::app::ObservationRuntime*> g_observation_runtime{nullptr};

}  // namespace

namespace afg::runtime {

bool install_observation(app::ObservationRuntime& runtime) {
    // 使用 CAS 实现“只允许一个运行时”的约束，不能覆盖已经安装的实例。
    app::ObservationRuntime* expected = nullptr;
    return g_observation_runtime.compare_exchange_strong(
        expected,
        &runtime,
        std::memory_order_release,
        std::memory_order_acquire);
}

void clear_observation(app::ObservationRuntime& runtime) {
    // expected 同时充当身份校验，过期实例无法卸载后来安装的运行时。
    app::ObservationRuntime* expected = &runtime;
    (void)g_observation_runtime.compare_exchange_strong(
        expected,
        nullptr,
        std::memory_order_release,
        std::memory_order_acquire);
}

data::ObservationView current_observation() {
    // 返回的是不可变快照视图，离开运行时锁后仍可安全读取。
    const auto* runtime =
        g_observation_runtime.load(std::memory_order_acquire);
    return runtime ? runtime->view() : data::ObservationView{};
}

bool advance_observation_world(core::WorldId world) {
    // 运行时生命周期由 main 控制；这里只做指针存在性判断并转发。
    auto* runtime = g_observation_runtime.load(std::memory_order_acquire);
    return runtime ? runtime->advance_world(world) : false;
}

bool advance_observation_session(
    core::SessionId session,
    core::WorldId world,
    core::BuildId build) {
    auto* runtime = g_observation_runtime.load(std::memory_order_acquire);
    return runtime
        ? runtime->advance_session(session, world, build)
        : false;
}

}  // namespace afg::runtime
