#pragma once

#include "../../Core/Types.h"
#include "Primitives.h"

#include <cstdint>
#include <string>
#include <vector>

namespace afg::data {

// 目标与本地玩家的关系由采集和规范化阶段确定，渲染、瞄准和雷达无需重新判断。
enum class TeamRelation {
    unknown,
    local,
    teammate,
    enemy,
};

// 玩家实体的最小领域表示；稳定 EntityId 用于跨流和控制面关联同一对象。
struct PlayerEntity {
    core::EntityId id;
    std::string display_name;
    TeamRelation relation = TeamRelation::unknown;
    Vec3 world_position;
};

using CharacterSet = std::vector<PlayerEntity>;

// 本地玩家状态，仅保存当前播放器相关的标识、武器、弹药和动作标志。
struct LocalPlayerState {
    core::EntityId entity;
    std::uint64_t weapon_id = 0;
    std::uint32_t ammo = 0;
    bool zooming = false;
    bool firing = false;
};

}  // namespace afg::data
