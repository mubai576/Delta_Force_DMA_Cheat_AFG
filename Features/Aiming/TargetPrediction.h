#pragma once

namespace afg::features::aiming {

struct WorldPoint3 {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};

// lead_delay_ms 只外推目标玩家速度；子弹飞行时间仅用于计算竖直下坠。
WorldPoint3 PredictTargetPosition(
    const WorldPoint3& target_position,
    const WorldPoint3& target_velocity,
    const WorldPoint3& shooter_position,
    double bullet_speed,
    double lead_delay_ms) noexcept;

}  // namespace afg::features::aiming
