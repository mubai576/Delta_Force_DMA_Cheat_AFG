#pragma once

#include "../../Data/Observation/ObservationAccess.h"
#include "../../Game/Readers/CameraReader.h"

#include <functional>
#include <memory>

namespace afg::acquisition {

struct CameraReadTargets {
    memory::Address camera_entry = 0;
    memory::Address matrix_pointer = 0;
    bool encrypted = false;
};

using CameraTargetsProvider = std::function<CameraReadTargets()>;
using EpochProvider = std::function<core::WorldEpoch()>;
using StopPredicate = std::function<bool()>;

class CameraPipeline {
public:
    CameraPipeline(
        const memory::MemorySession& memory,
        data::CameraPublisher& publisher,
        EpochProvider epoch,
        CameraTargetsProvider targets);

    bool update_once();
    void run(const StopPredicate& should_stop);

private:
    const memory::MemorySession& memory_;
    data::CameraPublisher& publisher_;
    EpochProvider epoch_;
    CameraTargetsProvider targets_;
    std::shared_ptr<const data::CameraState> last_good_;
    core::SteadyTime last_good_at_{};
    core::WorldEpoch last_epoch_{};
};

}  // namespace afg::acquisition
