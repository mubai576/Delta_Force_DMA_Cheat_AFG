#include "ObservationRuntime.h"

namespace afg::app {

bool ObservationRuntime::start(
    core::SessionId session,
    core::WorldId world,
    core::BuildId build) {
    // generation 单调递增，使同一会话重新启动时旧线程持有的 Epoch 也自动失效。
    std::lock_guard<std::mutex> lock(epoch_mutex_);
    return begin_locked(core::WorldEpoch{
        epoch_.generation + 1,
        session,
        world,
        build,
    });
}

bool ObservationRuntime::advance_world(core::WorldId world) {
    // 世界未变化时不制造无意义的代际切换，避免生产者缓存被反复清空。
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
    // 新会话必然建立新 Epoch，即使部分标识与旧会话相同。
    std::lock_guard<std::mutex> lock(epoch_mutex_);
    return begin_locked(core::WorldEpoch{
        epoch_.generation + 1,
        session,
        world,
        build,
    });
}

core::WorldEpoch ObservationRuntime::current_epoch() const {
    // 与 begin_locked 共用一把锁，保证 Epoch 元组不会出现半更新状态。
    std::lock_guard<std::mutex> lock(epoch_mutex_);
    return epoch_;
}

data::ObservationView ObservationRuntime::view() const {
    // Store 独立维护快照的线程安全；读取视图不需要持有 Epoch 互斥锁。
    return store_.view();
}

bool ObservationRuntime::publish_camera(
    const core::WorldEpoch& epoch,
    data::StreamUpdate<data::CameraState> update) {
    // 发布时仍传入生产者的 Epoch，由 Store 拒绝已过期的采集结果。
    return store_.publish_camera(epoch, std::move(update));
}

bool ObservationRuntime::begin_locked(core::WorldEpoch next) {
    // 先让 Store 接受新 Epoch，成功后才更新本类缓存；
    // 因而失败的切换不会造成“Store 与当前 Epoch 不一致”。
    if (!store_.begin_epoch(next)) {
        return false;
    }
    epoch_ = next;
    return true;
}

}  // namespace afg::app
