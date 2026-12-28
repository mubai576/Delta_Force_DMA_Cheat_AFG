#pragma once

#include "../../Core/Types.h"
#include "Primitives.h"

#include <cstdint>
#include <string>
#include <vector>

namespace afg::data {

enum class TeamRelation {
    unknown,
    local,
    teammate,
    enemy,
};

struct PlayerEntity {
    core::EntityId id;
    std::string display_name;
    TeamRelation relation = TeamRelation::unknown;
    Vec3 world_position;
};

using CharacterSet = std::vector<PlayerEntity>;

struct LocalPlayerState {
    core::EntityId entity;
    std::uint64_t weapon_id = 0;
    std::uint32_t ammo = 0;
    bool zooming = false;
    bool firing = false;
};

}  // namespace afg::data
