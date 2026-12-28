#pragma once

#include "../../Core/Types.h"

#include <cstdint>
#include <string>

namespace afg::data {

struct WorldState {
    core::WorldId world_id = 0;
    std::uint32_t map_id = 0;
    std::string map_key;
};

}  // namespace afg::data
