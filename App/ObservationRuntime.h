#pragma once

#include "../Data/Observation/ObservationStore.h"

#include <mutex>

namespace afg::app {

class ObservationRuntime final : public data::CameraPublisher {
public:
    bool start(
        core::SessionId session,
        core::WorldId world,
        core::BuildId build);
    bool advance_world(core::WorldId world);
    bool advance_session(
        core::SessionId session,
        core::WorldId world,
        core::BuildId build);

    core::WorldEpoch current_epoch() const;
    data::ObservationView view() const;

    bool publish_camera(
        const core::WorldEpoch& epoch,
        data::StreamUpdate<data::CameraState> update) override;

private:
    bool begin_locked(core::WorldEpoch next);

    data::ObservationStore store_;
    mutable std::mutex epoch_mutex_;
    core::WorldEpoch epoch_;
};

}  // namespace afg::app
