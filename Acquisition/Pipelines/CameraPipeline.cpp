#include "CameraPipeline.h"

#include <chrono>
#include <thread>
#include <utility>

namespace afg::acquisition {

CameraPipeline::CameraPipeline(
    const memory::MemorySession& memory,
    data::CameraPublisher& publisher,
    EpochProvider epoch,
    CameraTargetsProvider targets)
    : memory_(memory)
    , publisher_(publisher)
    , epoch_(std::move(epoch))
    , targets_(std::move(targets)) {}

bool CameraPipeline::update_once() {
    // 回调为空说明运行环境尚未完整初始化，本轮不产生任何观测更新。
    if (!epoch_ || !targets_) {
        return false;
    }
    const auto epoch_before_read = epoch_();
    if (!epoch_before_read.valid()) {
        // 当前没有可用的会话或世界标识，旧缓存已失去归属，必须一并清除。
        last_good_.reset();
        last_good_at_ = {};
        last_epoch_ = {};
        return publisher_.publish_camera(
            epoch_before_read,
            data::make_unavailable_update<data::CameraState>(
                core::SteadyTime::clock::now(),
                "observation epoch unavailable"));
    }
    if (epoch_before_read != last_epoch_) {
        // 新的世界或会话不能沿用上一 Epoch 的“最后一次有效相机”。
        last_good_.reset();
        last_good_at_ = {};
        last_epoch_ = epoch_before_read;
    }

    const auto current = targets_();
    const auto sample = game::read_camera(
        memory_,
        game::CameraReadInput{
            current.camera_entry,
            current.matrix_pointer,
            current.encrypted,
        });

    const auto now = core::SteadyTime::clock::now();
    const auto epoch_after_read = epoch_();
    if (!epoch_after_read.valid() || epoch_after_read != epoch_before_read) {
        // 读取跨越了世界切换：本次样本可能来自旧世界，因此直接丢弃，
        // 不发布成功快照，也不把旧数据伪装成当前结果。
        last_good_.reset();
        last_good_at_ = {};
        last_epoch_ = epoch_after_read;
        return false;
    }

    data::StreamUpdate<data::CameraState> update;
    if (sample.valid()) {
        // 成功样本保存为不可变共享快照，后续瞬时失败可继续引用同一份数据。
        last_good_ = std::make_shared<const data::CameraState>(sample.state);
        last_good_at_ = now;
        update.payload = last_good_;
        update.captured_at = now;
        update.validity = data::Validity::valid;
    } else if (sample.status == game::CameraReadStatus::session_changed) {
        // 会话切换代表旧地址空间已失效，不能降级为 partial。
        last_good_.reset();
        last_good_at_ = {};
        update.captured_at = now;
        update.validity = data::Validity::unavailable;
        update.reason = game::camera_read_reason(sample.status);
    } else if (last_good_) {
        // 普通读取失败只表示本轮没有刷新；保留最近有效值，同时把原始采集时间
        // 和失败原因一并发布，让消费者能够判断数据的陈旧程度。
        update.payload = last_good_;
        update.captured_at = last_good_at_;
        update.validity = data::Validity::partial;
        update.reason = game::camera_read_reason(sample.status);
    } else {
        // 从未成功采集过相机，没有可回退的数据，只能发布 unavailable。
        update.captured_at = now;
        update.validity = data::Validity::unavailable;
        update.reason = game::camera_read_reason(sample.status);
    }
    return publisher_.publish_camera(epoch_before_read, std::move(update));
}

void CameraPipeline::run(const StopPredicate& should_stop) {
    // 使用固定节拍而不是“每轮 sleep 固定时间”，避免读取耗时不断累积成漂移。
    // 单轮超过周期时不追补历史帧，直接把下一节拍对齐到当前时间。
    auto next = core::SteadyTime::clock::now();
    while (!should_stop || !should_stop()) {
        (void)update_once();
        next += std::chrono::microseconds(8333);
        const auto now = core::SteadyTime::clock::now();
        if (next > now) {
            std::this_thread::sleep_until(next);
        } else {
            next = now;
        }
        std::this_thread::yield();
    }
}

}  // namespace afg::acquisition
