#pragma once

#include "ReadPlan.h"

namespace afg::memory {

// 统一内存会话契约：封装会话身份、能力声明和声明式读取计划执行。
// 上层读取器只依赖本接口，后端实现负责把计划翻译成批量或链式设备请求。
class MemorySession {
public:
    virtual ~MemorySession() = default;

    virtual SessionIdentity identity() const = 0;
    virtual bool is_current(const SessionIdentity& identity) const = 0;
    virtual MemoryCapabilities capabilities() const = 0;
    virtual ReadPlanResult execute(const ReadPlan& plan) const = 0;
};

}  // namespace afg::memory
