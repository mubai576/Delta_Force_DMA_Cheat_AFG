#pragma once

#include <cstdint>
#include <limits>

namespace afg::features::aiming {

struct TriggerPolicy {
    // 触发成功后至少保持按下的时间；目标离开窗口时到该时长才允许释放。
    double minimum_hold_ms = 120.0;
};

TriggerPolicy SanitizeTriggerPolicy(const TriggerPolicy& policy) noexcept;

enum class FireCommand : std::uint8_t {
    none = 0,
    press = 1,
    release = 2,
};

struct TriggerSample {
    bool key_held = false;
    bool target_valid = false;
    // max(|dx|, |dy|) / tolerance；小于等于 1 表示位于触发窗口内。
    double error_ratio = std::numeric_limits<double>::infinity();
    double now_ms = 0.0;
};

struct TriggerDecision {
    FireCommand command = FireCommand::none;
    bool locked = false;
    bool down = false;
    bool in_window = false;
};

// 扳机有限状态机。硬件按键状态只在 AcknowledgePress/AcknowledgeRelease
// 成功后推进，因此底层节流或发送失败时不会重复累计时间或误判为已开火。
class TriggerController {
public:
    explicit TriggerController(TriggerPolicy policy = {}) noexcept;

    void Configure(TriggerPolicy policy) noexcept;
    const TriggerPolicy& policy() const noexcept;

    TriggerDecision Update(const TriggerSample& sample) noexcept;
    void AcknowledgePress(bool success, double now_ms) noexcept;
    void AcknowledgeRelease(bool success, double now_ms) noexcept;

    bool down() const noexcept;
    bool in_window() const noexcept;

private:
    double NormalizeNow(double now_ms) noexcept;

    TriggerPolicy policy_{};
    bool down_ = false;
    bool in_window_ = false;
    bool press_pending_ = false;
    bool release_pending_ = false;
    bool have_now_ = false;
    double press_started_ms_ = 0.0;
    double last_now_ms_ = 0.0;
};

}  // namespace afg::features::aiming
