#pragma once

#include "../../Data/Observation/ObservationAccess.h"
#include "../../Game/Readers/CameraReader.h"

#include <functional>
#include <memory>

namespace afg::acquisition {

// 从旧采集层解析出的相机内存定位点；该值只描述“从哪里读”，不携带观测结果。
struct CameraReadTargets {
    memory::Address camera_entry = 0;
    memory::Address matrix_pointer = 0;
    bool encrypted = false;
};

using CameraTargetsProvider = std::function<CameraReadTargets()>;
using EpochProvider = std::function<core::WorldEpoch()>;
using StopPredicate = std::function<bool()>;

// 相机观测的唯一生产者。
// 它把 Game 读取器返回的原始结果转换为带世界 Epoch 的不可变快照，
// 并通过 CameraPublisher 推送到统一数据面；消费者不直接调用本类。
class CameraPipeline {
public:
    CameraPipeline(
        const memory::MemorySession& memory,
        data::CameraPublisher& publisher,
        EpochProvider epoch,
        CameraTargetsProvider targets);

    // 执行一轮“读取前取 Epoch -> 批量读取 -> 读取后复核 Epoch”。
    // 世界在读取期间切换时丢弃结果，防止旧地图相机被发布到新世界。
    bool update_once();

    // 以约 120 Hz 调用 update_once，直到停止谓词返回 true。
    void run(const StopPredicate& should_stop);

private:
    const memory::MemorySession& memory_;
    data::CameraPublisher& publisher_;
    EpochProvider epoch_;
    CameraTargetsProvider targets_;
    std::shared_ptr<const data::CameraState> last_good_;
    core::SteadyTime last_good_at_{};
    core::WorldEpoch last_epoch_{};
};

}  // namespace afg::acquisition
