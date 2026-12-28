#pragma once

#include "../../../Core/Types.h"

#include <cstdint>

// 后端无关的存储访问基础类型；这里不出现 VMM、LeechCore 或 ATK 句柄，
// 使读取器和上层采集流程可以只依赖稳定契约。
namespace afg::memory {

using Address = std::uint64_t;
using RequestId = std::uint32_t;

constexpr Address kMinimumAddress = 0x10000ULL;
constexpr Address kMaximumAddress = 0x7FFFFFFFFFFFULL;

// 一次读取会话的身份：会话号、目标进程和模块基址任一变化都会使旧会话失效。
struct SessionIdentity {
    core::SessionId session = 0;
    std::uint32_t process_id = 0;
    Address module_base = 0;

    bool valid() const noexcept {
        return session != 0 && process_id != 0 && module_base != 0;
    }

    friend bool operator==(const SessionIdentity& left, const SessionIdentity& right) noexcept {
        return left.session == right.session &&
            left.process_id == right.process_id &&
            left.module_base == right.module_base;
    }

    friend bool operator!=(const SessionIdentity& left, const SessionIdentity& right) noexcept {
        return !(left == right);
    }
};

// 后端可选能力；调用方必须先检查能力，不能假设每个实现都支持链式依赖或线程捕获。
enum class MemoryCapability {
    batch_read,
    dependent_read,
    chained_batch,
    thread_context_capture,
};

// 当前后端实际暴露的能力集合，由 MemorySession::capabilities() 在每次查询时确定。
struct MemoryCapabilities {
    bool batch_read = false;
    bool dependent_read = false;
    bool chained_batch = false;
    bool thread_context_capture = false;

    bool supports(MemoryCapability capability) const noexcept {
        switch (capability) {
        case MemoryCapability::batch_read:
            return batch_read;
        case MemoryCapability::dependent_read:
            return dependent_read;
        case MemoryCapability::chained_batch:
            return chained_batch;
        case MemoryCapability::thread_context_capture:
            return thread_context_capture;
        }
        return false;
    }
};

}  // namespace afg::memory
