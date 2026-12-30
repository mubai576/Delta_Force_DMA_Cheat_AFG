#include "TriggerControl.h"

#include <algorithm>
#include <cmath>

namespace afg::features::aiming {

namespace {

constexpr double kMaxMinimumHoldMs = 2000.0;

double FiniteOrDefault(double value, double fallback) noexcept {
    return std::isfinite(value) ? value : fallback;
}

double ClampFinite(
    double value,
    double fallback,
    double minimum,
    double maximum) noexcept {
    return std::clamp(FiniteOrDefault(value, fallback), minimum, maximum);
}

}  // namespace

TriggerPolicy SanitizeTriggerPolicy(const TriggerPolicy& policy) noexcept {
    TriggerPolicy safe;
    safe.minimum_hold_ms = ClampFinite(
        policy.minimum_hold_ms,
        safe.minimum_hold_ms,
        0.0,
        kMaxMinimumHoldMs);
    return safe;
}

TriggerController::TriggerController(TriggerPolicy policy) noexcept
    : policy_(SanitizeTriggerPolicy(policy)) {}

void TriggerController::Configure(TriggerPolicy policy) noexcept {
    policy_ = SanitizeTriggerPolicy(policy);
}

const TriggerPolicy& TriggerController::policy() const noexcept {
    return policy_;
}

double TriggerController::NormalizeNow(double now_ms) noexcept {
    double now = std::isfinite(now_ms) ? now_ms : last_now_ms_;
    if (have_now_ && now < last_now_ms_) now = last_now_ms_;
    last_now_ms_ = now;
    have_now_ = true;
    return now;
}

TriggerDecision TriggerController::Update(const TriggerSample& sample) noexcept {
    TriggerDecision decision;
    const double now_ms = NormalizeNow(sample.now_ms);
    decision.locked = sample.key_held && sample.target_valid;

    if (!sample.key_held) {
        in_window_ = false;
        press_pending_ = false;
        if (down_ || release_pending_) {
            release_pending_ = true;
            decision.command = FireCommand::release;
        }
        decision.down = down_;
        decision.in_window = false;
        return decision;
    }

    const bool in_window = sample.target_valid &&
        std::isfinite(sample.error_ratio) &&
        sample.error_ratio >= 0.0 &&
        sample.error_ratio <= 1.0;
    in_window_ = in_window;

    if (release_pending_) {
        decision.command = FireCommand::release;
        decision.down = down_;
        decision.in_window = in_window;
        return decision;
    }

    if (!sample.target_valid) {
        press_pending_ = false;
        if (down_ &&
            now_ms - press_started_ms_ >= policy_.minimum_hold_ms) {
            release_pending_ = true;
            decision.command = FireCommand::release;
        }
        decision.down = down_;
        decision.in_window = false;
        return decision;
    }

    if (down_) {
        press_pending_ = false;
        if (!in_window &&
            now_ms - press_started_ms_ >= policy_.minimum_hold_ms) {
            release_pending_ = true;
            decision.command = FireCommand::release;
        }
    } else if (press_pending_) {
        if (in_window) {
            decision.command = FireCommand::press;
        } else {
            press_pending_ = false;
        }
    } else if (in_window) {
        press_pending_ = true;
        decision.command = FireCommand::press;
    }

    decision.down = down_;
    decision.in_window = in_window_;
    return decision;
}

void TriggerController::AcknowledgePress(
    bool success,
    double now_ms) noexcept {
    if (!press_pending_ || !success) return;
    const double now = NormalizeNow(now_ms);
    press_pending_ = false;
    down_ = true;
    press_started_ms_ = now;
}

void TriggerController::AcknowledgeRelease(
    bool success,
    double now_ms) noexcept {
    if (!release_pending_ && !down_) return;
    if (!success) {
        release_pending_ = true;
        return;
    }

    (void)NormalizeNow(now_ms);
    down_ = false;
    release_pending_ = false;
    press_pending_ = false;
}

bool TriggerController::down() const noexcept {
    return down_;
}

bool TriggerController::in_window() const noexcept {
    return in_window_;
}

}  // namespace afg::features::aiming
