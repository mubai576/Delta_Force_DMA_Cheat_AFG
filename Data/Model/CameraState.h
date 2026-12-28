#pragma once

#include "Primitives.h"

namespace afg::data {

struct CameraState {
    Vec3 world_location;
    float pitch_degrees = 0.0f;
    float yaw_degrees = 0.0f;
    float roll_degrees = 0.0f;
    float vertical_fov_degrees = 0.0f;
    Matrix4 view_projection;
};

}  // namespace afg::data
