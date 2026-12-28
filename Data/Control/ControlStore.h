#pragma once

#include "../StreamEnvelope.h"
#include "ControlTypes.h"

#include <memory>
#include <mutex>
#include <utility>

namespace afg::data {

// 控制面快照与观测数据面分离，但复用相同的 Epoch 和流信封语义，
// 使目标选择、输入意图及其派生结果能够带上来源时间和失效原因。
struct ControlSnapshot {
    core::WorldEpoch epoch;
    StreamSnapshot<TargetSelection> target_selection;
    StreamSnapshot<InputIntent> input_intent;
};

// 控制面只读视图，供 Overlay 展示当前选择和执行器校验输入意图。
class ControlView {
public:
    ControlView()
        : snapshot_(empty_snapshot()) {}

    explicit ControlView(std::shared_ptr<const ControlSnapshot> snapshot)
        : snapshot_(snapshot ? std::move(snapshot) : empty_snapshot()) {}

    core::WorldEpoch epoch() const noexcept {
        return snapshot_->epoch;
    }

    const StreamSnapshot<TargetSelection>& target_selection() const noexcept {
        return snapshot_->target_selection;
    }

    const StreamSnapshot<InputIntent>& input_intent() const noexcept {
        return snapshot_->input_intent;
    }

private:
    static std::shared_ptr<const ControlSnapshot> empty_snapshot() {
        static const auto snapshot = std::make_shared<const ControlSnapshot>();
        return snapshot;
    }

    std::shared_ptr<const ControlSnapshot> snapshot_;
};

class ControlReader {
public:
    virtual ~ControlReader() = default;
    virtual ControlView view() const = 0;
};

class ControlPublisher {
public:
    virtual ~ControlPublisher() = default;

    virtual bool begin_epoch(core::WorldEpoch epoch) = 0;
    virtual bool publish_target_selection(
        const core::WorldEpoch& epoch,
        StreamUpdate<TargetSelection> update) = 0;
    virtual bool publish_input_intent(
        const core::WorldEpoch& epoch,
        StreamUpdate<InputIntent> update) = 0;
};

// 控制面存储：与 ObservationStore 一样采用不可变快照发布，并拒绝跨 Epoch 写入。
class ControlStore final : public ControlReader, public ControlPublisher {
public:
    ControlStore()
        : ControlStore([]() { return core::SteadyTime::clock::now(); }) {}

    explicit ControlStore(core::Clock clock)
        : snapshot_(std::make_shared<const ControlSnapshot>())
        , clock_(std::move(clock)) {
        if (!clock_) {
            clock_ = []() { return core::SteadyTime::clock::now(); };
        }
    }

    ControlView view() const override {
        std::lock_guard<std::mutex> lock(mutex_);
        return ControlView(snapshot_);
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
        auto next = std::make_shared<ControlSnapshot>();
        next->epoch = epoch;
        snapshot_ = std::move(next);
        return true;
    }

    bool publish_target_selection(
        const core::WorldEpoch& epoch,
        StreamUpdate<TargetSelection> update) override {
        return publish(epoch, std::move(update), &ControlSnapshot::target_selection);
    }

    bool publish_input_intent(
        const core::WorldEpoch& epoch,
        StreamUpdate<InputIntent> update) override {
        return publish(epoch, std::move(update), &ControlSnapshot::input_intent);
    }

private:
    template <typename T>
    bool publish(
        const core::WorldEpoch& epoch,
        StreamUpdate<T> update,
        StreamSnapshot<T> ControlSnapshot::* slot) {
        if (!epoch.valid() || !is_publishable(update)) {
            return false;
        }
        std::lock_guard<std::mutex> lock(mutex_);
        if (!snapshot_->epoch.valid() || snapshot_->epoch != epoch) {
            return false;
        }
        auto next = std::make_shared<ControlSnapshot>(*snapshot_);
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
    std::shared_ptr<const ControlSnapshot> snapshot_;
    core::Clock clock_;
};

}  // namespace afg::data
