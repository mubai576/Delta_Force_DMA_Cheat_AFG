#pragma once

#include "../../Core/Types.h"

#include <cstdint>
#include <string>

namespace afg::data {

struct AimPoint {
    std::uint32_t bone_index = 0;
};

struct TargetSelection {
    core::EntityId target;
    AimPoint aim_point;
    core::SteadyTime selected_at{};
    std::string reason;

    bool has_target() const noexcept {
        return target.valid();
    }
};

struct InputIntent {
    core::EntityId target;
    bool aim_requested = false;
    bool trigger_requested = false;
    core::SteadyTime created_at{};
    std::string reason;
};

}  // namespace afg::data
