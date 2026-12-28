#include "LegacyCameraAccess.h"
#include "ObservationAccess.h"

#include <cstring>

namespace afg::runtime {

namespace {

void copy_camera(
    const data::CameraState& source,
    FMinimalViewInfo& camera,
    FMatrix& matrix) {
    camera.Location = FVector{
        source.world_location.x,
        source.world_location.y,
        source.world_location.z,
    };
    camera.Rotation = FRotator{
        source.pitch_degrees,
        source.yaw_degrees,
        source.roll_degrees,
    };
    camera.FOV = source.vertical_fov_degrees;
    std::memcpy(matrix.M, source.view_projection.values.data(), sizeof(matrix.M));
}

}  // namespace

bool snapshot_legacy_camera(FMinimalViewInfo& camera, FMatrix& matrix) {
    camera = FMinimalViewInfo{};
    matrix = FMatrix{};
    const auto view = current_observation();
    const auto& slot = view.camera();
    if (!slot.available()) {
        return false;
    }
    copy_camera(*slot.payload, camera, matrix);
    return true;
}

FMinimalViewInfo snapshot_legacy_camera() {
    FMinimalViewInfo camera{};
    FMatrix matrix;
    (void)snapshot_legacy_camera(camera, matrix);
    return camera;
}

bool snapshot_legacy_camera_location(FVector& location) {
    location = FVector{};
    const auto view = current_observation();
    const auto& slot = view.camera();
    if (!slot.available()) {
        return false;
    }
    location = FVector{
        slot.payload->world_location.x,
        slot.payload->world_location.y,
        slot.payload->world_location.z,
    };
    return true;
}

float snapshot_legacy_camera_fov() {
    const auto view = current_observation();
    const auto& slot = view.camera();
    return slot.available() ? slot.payload->vertical_fov_degrees : 0.0f;
}

}  // namespace afg::runtime
