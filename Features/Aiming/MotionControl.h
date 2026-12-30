#pragma once

#include <cstdint>

namespace afg::features::aiming {

struct PixelPoint {
    float x = 0.0f;
    float y = 0.0f;
};

// 每个新相机反馈帧只允许产生一次修正，X/Y 分别限制最大输出像素。
// 0 表示关闭该轴的自动修正。
struct AimTuning {
    float max_step_x = 70.0f;
    float max_step_y = 50.0f;
};

AimTuning SanitizeAimTuning(const AimTuning& tuning) noexcept;

// 直接误差修正：目标在相机下一帧出现新误差前，本次只输出完整误差，
// 再由 X/Y 限幅截断。没有额外响应增益、PID 或平滑系数。
PixelPoint ComputeAimStep(
    const PixelPoint& error_px,
    const AimTuning& tuning) noexcept;

enum class MotionOwner : std::uint8_t {
    none = 0,
    aim = 1,
    trigger_magnet = 3,
};

const char* MotionOwnerName(MotionOwner owner) noexcept;

struct MotionFrame {
    std::uint64_t epoch_generation = 0;
    std::uint64_t camera_revision = 0;
    double captured_at_seconds = 0.0;
};

bool SameMotionFrame(const MotionFrame& left, const MotionFrame& right) noexcept;

struct MotionRequest {
    bool active = false;
    MotionOwner owner = MotionOwner::none;
    std::uint64_t target_id = 0;
    MotionFrame frame{};
    PixelPoint error_px{};
};

struct MotionCommand {
    int dx = 0;
    int dy = 0;
    bool has_command = false;
    bool retry = false;
};

// 单个相对鼠标输出通道。它负责：
// 1. 同一相机修订号只计算一次修正，避免在旧反馈上重复叠加；
// 2. 发送失败时原样重试，不丢失已计算的修正；
// 3. 每次反馈独立量化为整数像素，0.5px 死区避免 ±1px 振荡；
// 4. 自瞄与磁性扳机共用单一输出通道，防止多个通道同时写鼠标。
class MotionController {
public:
    explicit MotionController(AimTuning tuning = {}) noexcept;

    void Configure(AimTuning tuning) noexcept;
    const AimTuning& tuning() const noexcept;

    // 返回待提交命令；发送后调用 Acknowledge(true)，失败则调用 Acknowledge(false)。
    MotionCommand Update(const MotionRequest& request) noexcept;
    void Acknowledge(bool sent) noexcept;

    // 取消未发送命令并清空反馈门控。不会产生反向修正。
    void Reset() noexcept;

    bool HasPending() const noexcept;
    MotionOwner pending_owner() const noexcept;

private:
    struct Pending {
        bool valid = false;
        MotionOwner owner = MotionOwner::none;
        std::uint64_t target_id = 0;
        MotionFrame frame{};
        int dx = 0;
        int dy = 0;
    };

    AimTuning tuning_{};
    bool have_frame_ = false;
    MotionFrame last_frame_{};
    Pending pending_{};
};

}  // namespace afg::features::aiming
