#pragma once

#include "../Data/Observation/ObservationStore.h"

#include <mutex>

namespace afg::app {

// 应用进程内的观测运行时，也是相机的具体 CameraPublisher。
// ObservationStore 负责版本化快照与发布规则，本类额外用互斥锁串行化
// “世界/会话切换”和 Epoch 读取，确保所有生产者看到一致的身份边界。
class ObservationRuntime final : public data::CameraPublisher {
public:
    // 建立新的运行会话；即使传入相同会话，也会通过递增 generation 开启新 Epoch。
    bool start(
        core::SessionId session,
        core::WorldId world,
        core::BuildId build);

    // 仅当世界标识真正变化时推进 Epoch，同世界调用保持幂等。
    bool advance_world(core::WorldId world);

    // 会话或构建版本变化时调用，无条件建立新 Epoch。
    bool advance_session(
        core::SessionId session,
        core::WorldId world,
        core::BuildId build);

    // 返回受互斥锁保护的当前 Epoch，供采集器做读取前后一致性校验。
    core::WorldEpoch current_epoch() const;

    // 返回统一数据面的只读视图，不暴露可变 Store。
    data::ObservationView view() const;

    // CameraPublisher 接口：Epoch 由 Store 再次校验，过期生产者的更新会被拒绝。
    bool publish_camera(
        const core::WorldEpoch& epoch,
        data::StreamUpdate<data::CameraState> update) override;

private:
    // 以下划线结尾的辅助函数要求调用方已经持有 epoch_mutex_。
    bool begin_locked(core::WorldEpoch next);

    data::ObservationStore store_;
    mutable std::mutex epoch_mutex_;
    core::WorldEpoch epoch_;
};

}  // namespace afg::app
