#pragma once

#include "../Contracts/MemorySession.h"

namespace afg::memory::atk {

// ATK 后端适配器：把统一读取计划落到现有 VMM/ATK 批量读取，并根据 ATK 能力
// 声明链式读取和线程上下文捕获是否可用。
class AtkMemorySession final : public MemorySession {
public:
    SessionIdentity identity() const override;
    bool is_current(const SessionIdentity& identity) const override;
    MemoryCapabilities capabilities() const override;
    ReadPlanResult execute(const ReadPlan& plan) const override;
};

}  // namespace afg::memory::atk
