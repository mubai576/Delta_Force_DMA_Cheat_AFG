#pragma once

#include "Primitives.h"

namespace afg::data {

// 相机观测快照：位置、欧拉角、垂直视场角和视图投影矩阵来自同一次采集批次，
// 消费者应在同一 ObservationView 中读取。
struct CameraState {
    Vec3 world_location;
    float pitch_degrees = 0.0f;
    float yaw_degrees = 0.0f;
    float roll_degrees = 0.0f;
    float vertical_fov_degrees = 0.0f;
    Matrix4 view_projection;
};

}  // namespace afg::data
