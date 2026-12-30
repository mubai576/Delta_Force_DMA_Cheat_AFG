#include "MotionControl.h"

#include <algorithm>
#include <cmath>

namespace afg::features::aiming {

namespace {

constexpr float kMaxStep = 2000.0f;
constexpr float kMaxSafePixels = 1000000.0f;
constexpr float kSubpixelDeadband = 0.5f;

float FiniteOrDefault(float value, float fallback) noexcept {
    return std::isfinite(value) ? value : fallback;
}

float ClampFinite(
    float value,
    float fallback,
    float minimum,
    float maximum) noexcept {
    return std::clamp(FiniteOrDefault(value, fallback), minimum, maximum);
}

int RoundClamped(float value) noexcept {
    if (!std::isfinite(value)) return 0;
    const double clamped = std::clamp(
        static_cast<double>(value),
        -static_cast<double>(kMaxSafePixels),
        static_cast<double>(kMaxSafePixels));
    return static_cast<int>(std::lround(clamped));
}

int QuantizeStep(float value) noexcept {
    if (!std::isfinite(value) || std::fabs(value) <= kSubpixelDeadband) {
        return 0;
    }
    return RoundClamped(value);
}

}  // namespace

AimTuning SanitizeAimTuning(const AimTuning& tuning) noexcept {
    AimTuning sanitized;
    sanitized.max_step_x = ClampFinite(
        tuning.max_step_x, sanitized.max_step_x, 0.0f, kMaxStep);
    sanitized.max_step_y = ClampFinite(
        tuning.max_step_y, sanitized.max_step_y, 0.0f, kMaxStep);
    return sanitized;
}

PixelPoint ComputeAimStep(
    const PixelPoint& error_px,
    const AimTuning& tuning) noexcept {
    const AimTuning safe = SanitizeAimTuning(tuning);
    if (!std::isfinite(error_px.x) ||
        !std::isfinite(error_px.y)) {
        return {};
    }

    return PixelPoint{
        std::clamp(error_px.x, -safe.max_step_x, safe.max_step_x),
        std::clamp(error_px.y, -safe.max_step_y, safe.max_step_y),
    };
}

const char* MotionOwnerName(MotionOwner owner) noexcept {
    switch (owner) {
    case MotionOwner::aim:
        return "aim";
    case MotionOwner::trigger_magnet:
        return "trigger_magnet";
    case MotionOwner::none:
    default:
        return "none";
    }
}

bool SameMotionFrame(const MotionFrame& left, const MotionFrame& right) noexcept {
    return left.epoch_generation == right.epoch_generation &&
        left.camera_revision == right.camera_revision;
}

namespace {

bool IsNewerMotionFrame(
    const MotionFrame& candidate,
    const MotionFrame& current) noexcept {
    if (candidate.epoch_generation != current.epoch_generation) {
        return candidate.epoch_generation > current.epoch_generation;
    }
    const bool have_capture_times =
        std::isfinite(candidate.captured_at_seconds) &&
        std::isfinite(current.captured_at_seconds) &&
        !(candidate.captured_at_seconds == 0.0 &&
          current.captured_at_seconds == 0.0);
    if (have_capture_times) {
        return candidate.captured_at_seconds > current.captured_at_seconds;
    }
    return candidate.camera_revision > current.camera_revision;
}

}  // namespace

MotionController::MotionController(AimTuning tuning) noexcept
    : tuning_(SanitizeAimTuning(tuning)) {}

void MotionController::Configure(AimTuning tuning) noexcept {
    tuning_ = SanitizeAimTuning(tuning);
}

const AimTuning& MotionController::tuning() const noexcept {
    return tuning_;
}

MotionCommand MotionController::Update(const MotionRequest& request) noexcept {
    if (!request.active || request.owner == MotionOwner::none) {
        Reset();
        return {};
    }

    if (pending_.valid) {
        const bool same_pending_owner =
            pending_.owner == request.owner &&
            pending_.target_id == request.target_id &&
            pending_.frame.epoch_generation == request.frame.epoch_generation;
        if (same_pending_owner) {
            if (IsNewerMotionFrame(request.frame, pending_.frame)) {
                pending_.frame = request.frame;
            }
            return MotionCommand{
                pending_.dx,
                pending_.dy,
                true,
                true,
            };
        }

        // 旧目标的未发送命令不能跨目标执行；该帧尚未被消费，可由新目标重新计算。
        pending_ = Pending{};
    }

    if (have_frame_ &&
        last_frame_.epoch_generation == request.frame.epoch_generation) {
        const bool have_capture_times =
            std::isfinite(last_frame_.captured_at_seconds) &&
            std::isfinite(request.frame.captured_at_seconds) &&
            !(last_frame_.captured_at_seconds == 0.0 &&
              request.frame.captured_at_seconds == 0.0);
        if (have_capture_times) {
            // partial 重发可能递增 revision，但采集时间不变；这种快照不是新反馈。
            if (request.frame.captured_at_seconds <=
                last_frame_.captured_at_seconds) {
                return {};
            }
        } else if (SameMotionFrame(last_frame_, request.frame)) {
            return {};
        }
    }

    if (have_frame_ &&
        last_frame_.epoch_generation != request.frame.epoch_generation) {
        have_frame_ = false;
    }

    const PixelPoint step = ComputeAimStep(request.error_px, tuning_);
    const int dx = QuantizeStep(step.x);
    const int dy = QuantizeStep(step.y);
    if (dx == 0 && dy == 0) {
        have_frame_ = true;
        last_frame_ = request.frame;
        return {};
    }

    pending_ = Pending{
        true,
        request.owner,
        request.target_id,
        request.frame,
        dx,
        dy,
    };
    return MotionCommand{ dx, dy, true, false };
}

void MotionController::Acknowledge(bool sent) noexcept {
    if (!pending_.valid || !sent) return;

    have_frame_ = true;
    last_frame_ = pending_.frame;
    pending_ = Pending{};
}

void MotionController::Reset() noexcept {
    have_frame_ = false;
    last_frame_ = MotionFrame{};
    pending_ = Pending{};
}

bool MotionController::HasPending() const noexcept {
    return pending_.valid;
}

MotionOwner MotionController::pending_owner() const noexcept {
    return pending_.owner;
}

}  // namespace afg::features::aiming
