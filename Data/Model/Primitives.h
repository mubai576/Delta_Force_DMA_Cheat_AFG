#pragma once

#include <array>

namespace afg::data {

// 领域模型使用的轻量数学值类型，不包含游戏对象地址或后端专用数据结构。
struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

// 4x4 变换矩阵；默认值为单位矩阵，供相机投影等领域状态复用。
struct Matrix4 {
    std::array<float, 16> values{
        1, 0, 0, 0,
        0, 1, 0, 0,
        0, 0, 1, 0,
        0, 0, 0, 1,
    };
};

}  // namespace afg::data
