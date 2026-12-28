#pragma once

#include "../Data/Observation/ObservationView.h"

namespace afg::app {
class ObservationRuntime;
}

namespace afg::runtime {

bool install_observation(app::ObservationRuntime& runtime);
void clear_observation(app::ObservationRuntime& runtime);
data::ObservationView current_observation();
bool advance_observation_world(core::WorldId world);
bool advance_observation_session(
    core::SessionId session,
    core::WorldId world,
    core::BuildId build);

}  // namespace afg::runtime
