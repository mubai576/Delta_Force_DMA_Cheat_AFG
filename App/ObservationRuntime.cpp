#include "ObservationRuntime.h"

namespace afg::app {

bool ObservationRuntime::start(
    core::SessionId session,
    core::WorldId world,
    core::BuildId build) {
    std::lock_guard<std::mutex> lock(epoch_mutex_);
    return begin_locked(core::WorldEpoch{
        epoch_.generation + 1,
        session,
        world,
        build,
    });
}

bool ObservationRuntime::advance_world(core::WorldId world) {
    std::lock_guard<std::mutex> lock(epoch_mutex_);
    if (!epoch_.valid()) {
        return false;
    }
    if (epoch_.world == world) {
        return true;
    }
    return begin_locked(core::WorldEpoch{
        epoch_.generation + 1,
        epoch_.session,
        world,
        epoch_.build,
    });
}

bool ObservationRuntime::advance_session(
    core::SessionId session,
    core::WorldId world,
    core::BuildId build) {
    std::lock_guard<std::mutex> lock(epoch_mutex_);
    return begin_locked(core::WorldEpoch{
        epoch_.generation + 1,
        session,
        world,
        build,
    });
}

core::WorldEpoch ObservationRuntime::current_epoch() const {
    std::lock_guard<std::mutex> lock(epoch_mutex_);
    return epoch_;
}

data::ObservationView ObservationRuntime::view() const {
    return store_.view();
}

bool ObservationRuntime::publish_camera(
    const core::WorldEpoch& epoch,
    data::StreamUpdate<data::CameraState> update) {
    return store_.publish_camera(epoch, std::move(update));
}

bool ObservationRuntime::begin_locked(core::WorldEpoch next) {
    if (!store_.begin_epoch(next)) {
        return false;
    }
    epoch_ = next;
    return true;
}

}  // namespace afg::app
