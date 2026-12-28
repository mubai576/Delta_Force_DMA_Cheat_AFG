#pragma once

#include "../../Data/Model/CameraState.h"
#include "../../Platform/Memory/Contracts/MemorySession.h"

namespace afg::game {

struct CameraReadInput {
    memory::Address camera_entry = 0;
    memory::Address matrix_pointer = 0;
    bool encrypted = false;
};

enum class CameraReadStatus {
    valid,
    invalid_input,
    read_failed,
    invalid_sample,
    session_changed,
};

struct CameraReadResult {
    CameraReadStatus status = CameraReadStatus::invalid_input;
    data::CameraState state;

    bool valid() const noexcept {
        return status == CameraReadStatus::valid;
    }
};

CameraReadResult read_camera(
    const memory::MemorySession& memory,
    const CameraReadInput& input);

const char* camera_read_reason(CameraReadStatus status) noexcept;

}  // namespace afg::game
