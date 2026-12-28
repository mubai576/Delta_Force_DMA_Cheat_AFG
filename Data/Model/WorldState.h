#pragma once

#include "../../Core/Types.h"

#include <cstdint>
#include <string>

namespace afg::data {

// 当前游戏世界和地图的规范化标识；与 WorldEpoch 一起区分世界切换前后的数据。
struct WorldState {
    core::WorldId world_id = 0;
    std::uint32_t map_id = 0;
    std::string map_key;
};

}  // namespace afg::data
