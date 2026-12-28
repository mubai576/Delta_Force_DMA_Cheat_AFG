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
    if (!epoch_ || !targets_) {
        return false;
    }
    const auto epoch_before_read = epoch_();
    if (!epoch_before_read.valid()) {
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
        last_good_.reset();
        last_good_at_ = {};
        last_epoch_ = epoch_after_read;
        return false;
    }

    data::StreamUpdate<data::CameraState> update;
    if (sample.valid()) {
        last_good_ = std::make_shared<const data::CameraState>(sample.state);
        last_good_at_ = now;
        update.payload = last_good_;
        update.captured_at = now;
        update.validity = data::Validity::valid;
    } else if (sample.status == game::CameraReadStatus::session_changed) {
        last_good_.reset();
        last_good_at_ = {};
        update.captured_at = now;
        update.validity = data::Validity::unavailable;
        update.reason = game::camera_read_reason(sample.status);
    } else if (last_good_) {
        update.payload = last_good_;
        update.captured_at = last_good_at_;
        update.validity = data::Validity::partial;
        update.reason = game::camera_read_reason(sample.status);
    } else {
        update.captured_at = now;
        update.validity = data::Validity::unavailable;
        update.reason = game::camera_read_reason(sample.status);
    }
    return publisher_.publish_camera(epoch_before_read, std::move(update));
}

void CameraPipeline::run(const StopPredicate& should_stop) {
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
