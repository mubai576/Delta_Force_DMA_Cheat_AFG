#pragma once

#include "../../../Core/Types.h"

#include <cstdint>

namespace afg::memory {

using Address = std::uint64_t;
using RequestId = std::uint32_t;

constexpr Address kMinimumAddress = 0x10000ULL;
constexpr Address kMaximumAddress = 0x7FFFFFFFFFFFULL;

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

enum class MemoryCapability {
    batch_read,
    dependent_read,
    chained_batch,
    thread_context_capture,
};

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
