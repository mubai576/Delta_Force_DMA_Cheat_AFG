#include "ObservationAccess.h"
#include "ObservationRuntime.h"

#include <atomic>

namespace {

std::atomic<afg::app::ObservationRuntime*> g_observation_runtime{nullptr};

}  // namespace

namespace afg::runtime {

bool install_observation(app::ObservationRuntime& runtime) {
    app::ObservationRuntime* expected = nullptr;
    return g_observation_runtime.compare_exchange_strong(
        expected,
        &runtime,
        std::memory_order_release,
        std::memory_order_acquire);
}

void clear_observation(app::ObservationRuntime& runtime) {
    app::ObservationRuntime* expected = &runtime;
    (void)g_observation_runtime.compare_exchange_strong(
        expected,
        nullptr,
        std::memory_order_release,
        std::memory_order_acquire);
}

data::ObservationView current_observation() {
    const auto* runtime =
        g_observation_runtime.load(std::memory_order_acquire);
    return runtime ? runtime->view() : data::ObservationView{};
}

bool advance_observation_world(core::WorldId world) {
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
