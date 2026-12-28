#pragma once

#include "../../Core/Types.h"

#include <cstdint>
#include <string>

namespace afg::data {

// 控制面描述“系统希望采取什么动作”，不属于从游戏世界读取的观测事实。
// 目标选择和输入意图通过 EntityId 引用观测实体，不复制或回写观测数据。
// 瞄准点描述目标上的具体骨骼或位置索引。
struct AimPoint {
    std::uint32_t bone_index = 0;
};

// 目标选择结果：记录被选实体、瞄准点、选择时间和原因，供显示与执行阶段复核。
struct TargetSelection {
    core::EntityId target;
    AimPoint aim_point;
    core::SteadyTime selected_at{};
    std::string reason;

    bool has_target() const noexcept {
        return target.valid();
    }
};

// 控制端提交给输入执行器的动作意图；执行前仍需用最新观测快照校验目标有效性。
struct InputIntent {
    core::EntityId target;
    bool aim_requested = false;
    bool trigger_requested = false;
    core::SteadyTime created_at{};
    std::string reason;
};

}  // namespace afg::data
