#pragma once

#include "../../Data/Model/CameraState.h"
#include "../../Platform/Memory/Contracts/MemorySession.h"

namespace afg::game {

// 一次相机读取所需的游戏内存定位信息。
// 加密路径只需要 camera_entry；明文路径还需要投影矩阵指针。
struct CameraReadInput {
    memory::Address camera_entry = 0;
    memory::Address matrix_pointer = 0;
    bool encrypted = false;
};

// 读取结果的状态与异常原因分离，便于采集流水线区分“暂时读失败”和
// “内存会话已经切换”两种情况，从而决定保留旧快照还是立即清空。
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

// 通过统一 MemorySession 批量读取相机数据并做语义校验。
// 函数只读取并返回不可变结果，不写入全局状态，也不发布观测快照。
CameraReadResult read_camera(
    const memory::MemorySession& memory,
    const CameraReadInput& input);

// 将读取状态转换为稳定、可记录的英文诊断文本。
const char* camera_read_reason(CameraReadStatus status) noexcept;

}  // namespace afg::game
