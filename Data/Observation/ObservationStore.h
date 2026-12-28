#pragma once

#include "ObservationAccess.h"

#include <mutex>
#include <utility>

namespace afg::data {

// 统一观测存储：发布时复制快照并只替换目标流，读取端拿到旧或新完整版本。
// Epoch 不匹配的迟到发布会被拒绝，避免世界切换后的数据贴到新世界。
class ObservationStore final : public ObservationReader, public ObservationPublisher {
public:
    ObservationStore()
        : ObservationStore([]() { return core::SteadyTime::clock::now(); }) {}

    explicit ObservationStore(core::Clock clock)
        : snapshot_(std::make_shared<const ObservationSnapshot>())
        , clock_(std::move(clock)) {
        if (!clock_) {
            clock_ = []() { return core::SteadyTime::clock::now(); };
        }
    }

    ObservationView view() const override {
        std::lock_guard<std::mutex> lock(mutex_);
        return ObservationView(snapshot_);
    }

    bool begin_epoch(core::WorldEpoch epoch) override {
        if (!epoch.valid()) {
            return false;
        }
        std::lock_guard<std::mutex> lock(mutex_);
        if (snapshot_->epoch.valid() &&
            epoch.generation <= snapshot_->epoch.generation) {
            return false;
        }
        auto next = std::make_shared<ObservationSnapshot>();
        next->epoch = epoch;
        snapshot_ = std::move(next);
        return true;
    }

    bool publish_world(
        const core::WorldEpoch& epoch,
        StreamUpdate<WorldState> update) override {
        return publish(epoch, std::move(update), &ObservationSnapshot::world);
    }

    bool publish_camera(
        const core::WorldEpoch& epoch,
        StreamUpdate<CameraState> update) override {
        return publish(epoch, std::move(update), &ObservationSnapshot::camera);
    }

    bool publish_characters(
        const core::WorldEpoch& epoch,
        StreamUpdate<CharacterSet> update) override {
        return publish(epoch, std::move(update), &ObservationSnapshot::characters);
    }

    bool publish_local_player(
        const core::WorldEpoch& epoch,
        StreamUpdate<LocalPlayerState> update) override {
        return publish(epoch, std::move(update), &ObservationSnapshot::local_player);
    }

private:
    template <typename T>
    bool publish(
        const core::WorldEpoch& epoch,
        StreamUpdate<T> update,
        StreamSnapshot<T> ObservationSnapshot::* slot) {
        if (!epoch.valid() || !is_publishable(update)) {
            return false;
        }
        std::lock_guard<std::mutex> lock(mutex_);
        if (!snapshot_->epoch.valid() || snapshot_->epoch != epoch) {
            return false;
        }
        auto next = std::make_shared<ObservationSnapshot>(*snapshot_);
        const auto& current = (*next).*slot;
        auto replacement = make_snapshot(
            update,
            current.revision + 1,
            clock_());
        (*next).*slot = std::move(replacement);
        snapshot_ = std::move(next);
        return true;
    }

    mutable std::mutex mutex_;
    std::shared_ptr<const ObservationSnapshot> snapshot_;
    core::Clock clock_;
};

}  // namespace afg::data
