#pragma once

#include "../struct.h"

namespace afg::runtime {

// 旧相机访问兼容层：从统一相机的只读视图复制到旧 FMinimalViewInfo/FMatrix。
// 它只做单向适配，不写回数据面，也不是新的相机生产者。
bool snapshot_legacy_camera(FMinimalViewInfo& camera, FMatrix& matrix);

// 仅返回旧结构相机字段的便利重载；数据不可用时返回零初始化结构。
FMinimalViewInfo snapshot_legacy_camera();

// 输出当前相机世界坐标；槽位不可用时将输出清零并返回 false。
bool snapshot_legacy_camera_location(FVector& location);

// 返回当前垂直 FOV；数据不可用时返回 0。
float snapshot_legacy_camera_fov();

}  // namespace afg::runtime
