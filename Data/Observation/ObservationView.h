#pragma once

#include "../Model/CameraState.h"
#include "../Model/PlayerState.h"
#include "../Model/WorldState.h"
#include "../StreamEnvelope.h"

#include <memory>

namespace afg::data {

// 同一逻辑时刻的一组观测流。ObservationStore 每次发布都会替换整个只读快照，
// 视图持有共享指针，读取各流时不需要再次加锁。
struct ObservationSnapshot {
    core::WorldEpoch epoch;
    StreamSnapshot<WorldState> world;
    StreamSnapshot<CameraState> camera;
    StreamSnapshot<CharacterSet> characters;
    StreamSnapshot<LocalPlayerState> local_player;
};

// 消费者取得的只读视图；各流仍保留自己的修订号、采集时间、有效性和原因。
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
