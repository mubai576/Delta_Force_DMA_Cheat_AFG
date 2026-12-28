#pragma once

#include "../struct.h"

namespace afg::runtime {

bool snapshot_legacy_camera(FMinimalViewInfo& camera, FMatrix& matrix);
FMinimalViewInfo snapshot_legacy_camera();
bool snapshot_legacy_camera_location(FVector& location);
float snapshot_legacy_camera_fov();

}  // namespace afg::runtime
