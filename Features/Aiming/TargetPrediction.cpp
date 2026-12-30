#include "TargetPrediction.h"

#include <algorithm>
#include <cmath>

namespace afg::features::aiming {

namespace {

constexpr double kFallbackBulletSpeed = 80000.0;
constexpr double kMaxLeadDelayMs = 300.0;
constexpr double kMaxFlightTimeSeconds = 5.0;
constexpr double kGravityDropFactor = 230.0;

bool IsFinite(const WorldPoint3& point) noexcept {
    return std::isfinite(point.x) &&
        std::isfinite(point.y) &&
        std::isfinite(point.z);
}

}  // namespace

WorldPoint3 PredictTargetPosition(
    const WorldPoint3& target_position,
    const WorldPoint3& target_velocity,
    const WorldPoint3& shooter_position,
    double bullet_speed,
    double lead_delay_ms) noexcept {
    if (!IsFinite(target_position) || !IsFinite(target_velocity)) {
        return target_position;
    }

    if (!std::isfinite(lead_delay_ms)) lead_delay_ms = 0.0;
    lead_delay_ms = std::clamp(lead_delay_ms, 0.0, kMaxLeadDelayMs);
    const double lead_seconds = lead_delay_ms * 0.001;

    WorldPoint3 predicted{
        target_position.x + target_velocity.x * lead_seconds,
        target_position.y + target_velocity.y * lead_seconds,
        target_position.z + target_velocity.z * lead_seconds,
    };

    if (!IsFinite(predicted) || !IsFinite(shooter_position)) {
        return target_position;
    }

    if (!std::isfinite(bullet_speed) || bullet_speed <= 1.0) {
        bullet_speed = kFallbackBulletSpeed;
    }
    const double dx = target_position.x - shooter_position.x;
    const double dy = target_position.y - shooter_position.y;
    const double dz = target_position.z - shooter_position.z;
    const double distance = std::sqrt(dx * dx + dy * dy + dz * dz);
    const double flight_time = distance / bullet_speed;
    if (!std::isfinite(flight_time) ||
        flight_time < 0.0 ||
        flight_time > kMaxFlightTimeSeconds) {
        return predicted;
    }

    predicted.z += kGravityDropFactor * flight_time * flight_time;
    return IsFinite(predicted) ? predicted : target_position;
}

}  // namespace afg::features::aiming
