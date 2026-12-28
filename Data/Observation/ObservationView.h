#pragma once

#include "../Model/CameraState.h"
#include "../Model/PlayerState.h"
#include "../Model/WorldState.h"
#include "../StreamEnvelope.h"

#include <memory>

namespace afg::data {

struct ObservationSnapshot {
    core::WorldEpoch epoch;
    StreamSnapshot<WorldState> world;
    StreamSnapshot<CameraState> camera;
    StreamSnapshot<CharacterSet> characters;
    StreamSnapshot<LocalPlayerState> local_player;
};

class ObservationView {
public:
    ObservationView()
        : snapshot_(empty_snapshot()) {}

    explicit ObservationView(std::shared_ptr<const ObservationSnapshot> snapshot)
        : snapshot_(snapshot ? std::move(snapshot) : empty_snapshot()) {}

    core::WorldEpoch epoch() const noexcept {
        return snapshot_->epoch;
    }

    const StreamSnapshot<WorldState>& world() const noexcept {
        return snapshot_->world;
    }

    const StreamSnapshot<CameraState>& camera() const noexcept {
        return snapshot_->camera;
    }

    const StreamSnapshot<CharacterSet>& characters() const noexcept {
        return snapshot_->characters;
    }

    const StreamSnapshot<LocalPlayerState>& local_player() const noexcept {
        return snapshot_->local_player;
    }

private:
    static std::shared_ptr<const ObservationSnapshot> empty_snapshot() {
        static const auto snapshot = std::make_shared<const ObservationSnapshot>();
        return snapshot;
    }

    std::shared_ptr<const ObservationSnapshot> snapshot_;
};

}  // namespace afg::data
