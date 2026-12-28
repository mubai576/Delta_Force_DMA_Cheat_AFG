#include "CameraReader.h"

#include <cmath>
#include <cstdint>
#include <vector>

namespace afg::game {

namespace {

struct RawCameraSample {
    float location_x = 0.0f;
    float location_y = 0.0f;
    float location_z = 0.0f;
    float pitch = 0.0f;
    float yaw = 0.0f;
    float roll = 0.0f;
    float fov = 0.0f;
};

static_assert(
    sizeof(RawCameraSample) == 7 * sizeof(float),
    "camera sample must match the UE minimal view layout");

bool finite_camera(const RawCameraSample& sample) noexcept {
    return std::isfinite(sample.location_x) &&
        std::isfinite(sample.location_y) &&
        std::isfinite(sample.location_z) &&
        std::isfinite(sample.pitch) &&
        std::isfinite(sample.yaw) &&
        std::isfinite(sample.roll) &&
        std::isfinite(sample.fov) &&
        sample.fov > 1.0f && sample.fov < 179.0f &&
        !(sample.location_x == 0.0f &&
          sample.location_y == 0.0f &&
          sample.location_z == 0.0f);
}

memory::ReadRequest make_request(
    memory::RequestId id,
    memory::Address address,
    void* destination,
    std::uint32_t size) {
    memory::ReadRequest request;
    request.id = id;
    request.address = address;
    request.destination = static_cast<std::uint8_t*>(destination);
    request.size = size;
    return request;
}

memory::ReadPlan make_encrypted_plan(
    memory::Address entry,
    RawCameraSample& sample) {
    memory::ReadPlan plan;
    plan.rounds.push_back(memory::ReadRound{{
        make_request(1, entry + 0x00, &sample.location_x, sizeof(float)),
        make_request(2, entry + 0x04, &sample.location_y, sizeof(float)),
        make_request(3, entry + 0x08, &sample.location_z, sizeof(float)),
        make_request(4, entry + 0x10, &sample.pitch, sizeof(float)),
        make_request(5, entry + 0x14, &sample.yaw, sizeof(float)),
        make_request(6, entry + 0x18, &sample.roll, sizeof(float)),
        make_request(7, entry + 0x1C, &sample.fov, sizeof(float)),
    }});
    return plan;
}

memory::ReadPlan make_plain_plan(
    memory::Address entry,
    memory::Address matrix,
    RawCameraSample& sample,
    data::CameraState& state) {
    memory::ReadPlan plan;
    plan.rounds.push_back(memory::ReadRound{{
        make_request(1, matrix, state.view_projection.values.data(),
            static_cast<std::uint32_t>(
                state.view_projection.values.size() * sizeof(float))),
        make_request(2, entry, &sample,
            static_cast<std::uint32_t>(sizeof(sample))),
    }});
    return plan;
}

void assign_sample(const RawCameraSample& sample, data::CameraState& state) {
    state.world_location = data::Vec3{
        sample.location_x,
        sample.location_y,
        sample.location_z,
    };
    state.pitch_degrees = sample.pitch;
    state.yaw_degrees = sample.yaw;
    state.roll_degrees = sample.roll;
    state.vertical_fov_degrees = sample.fov;
}

}  // namespace

CameraReadResult read_camera(
    const memory::MemorySession& memory,
    const CameraReadInput& input) {
    CameraReadResult result;
    if (input.camera_entry == 0 ||
        (!input.encrypted && input.matrix_pointer == 0)) {
        result.status = CameraReadStatus::invalid_input;
        return result;
    }

    RawCameraSample sample;
    const auto plan = input.encrypted
        ? make_encrypted_plan(input.camera_entry, sample)
        : make_plain_plan(
            input.camera_entry,
            input.matrix_pointer,
            sample,
            result.state);
    const auto memory_result = memory.execute(plan);
    if (memory_result.status == memory::ReadPlanStatus::session_changed) {
        result.status = CameraReadStatus::session_changed;
        return result;
    }
    if (memory_result.status != memory::ReadPlanStatus::ok) {
        result.status = CameraReadStatus::read_failed;
        return result;
    }
    if (!finite_camera(sample)) {
        result.status = CameraReadStatus::invalid_sample;
        return result;
    }
    assign_sample(sample, result.state);
    result.status = CameraReadStatus::valid;
    return result;
}

const char* camera_read_reason(CameraReadStatus status) noexcept {
    switch (status) {
    case CameraReadStatus::valid:
        return "valid";
    case CameraReadStatus::invalid_input:
        return "camera source pointer unavailable";
    case CameraReadStatus::read_failed:
        return "camera batch read failed";
    case CameraReadStatus::invalid_sample:
        return "camera sample invalid";
    case CameraReadStatus::session_changed:
        return "memory session changed";
    }
    return "unknown camera read state";
}

}  // namespace afg::game
