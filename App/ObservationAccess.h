#pragma once

#include "../Data/Observation/ObservationView.h"

namespace afg::app {
class ObservationRuntime;
}

namespace afg::runtime {

// 安装进程内唯一的观测运行时。仅在槽位为空时成功，
// 调用方必须保证 runtime 在成功安装期间持续存活。
bool install_observation(app::ObservationRuntime& runtime);

// 仅当当前安装的实例正是 runtime 时才卸载，避免旧实例误清除新实例。
void clear_observation(app::ObservationRuntime& runtime);

// 获取当前观测数据面的轻量只读视图；尚未安装运行时则返回空视图。
data::ObservationView current_observation();

// 转发到当前运行时。世界保持不变时 advance_world 为幂等操作；
// 未安装运行时或当前 Epoch 无效时返回 false。
bool advance_observation_world(core::WorldId world);

// 登记新的会话、世界和构建版本，并推进全局 Epoch。
bool advance_observation_session(
    core::SessionId session,
    core::WorldId world,
    core::BuildId build);

}  // namespace afg::runtime
