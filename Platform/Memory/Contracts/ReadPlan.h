#pragma once

#include "Types.h"

#include <cstdint>
#include <vector>

namespace afg::memory {

enum class ReadRequirement {
    required,
    optional,
};

enum class FailureFill {
    none,
    zero,
};

struct DerivedAddress {
    RequestId source_id = 0;
    std::uint8_t source_offset = 0;
    std::int64_t addend = 0;
};

struct ReadRequest {
    RequestId id = 0;
    Address address = 0;
    bool derive_address = false;
    DerivedAddress derived;
    std::uint8_t* destination = nullptr;
    std::uint32_t size = 0;
    ReadRequirement requirement = ReadRequirement::required;
    FailureFill failure_fill = FailureFill::none;
};

struct ReadRound {
    std::vector<ReadRequest> requests;
};

struct ReadPlan {
    std::vector<ReadRound> rounds;
};

enum class ReadItemStatus {
    invalid_request,
    completed,
    partial,
    failed,
    dependency_unavailable,
    session_changed,
};

struct ReadItemResult {
    RequestId id = 0;
    ReadItemStatus status = ReadItemStatus::invalid_request;
    std::uint32_t bytes_read = 0;

    bool completed() const noexcept {
        return status == ReadItemStatus::completed;
    }
};

enum class ReadPlanStatus {
    invalid,
    ok,
    partial,
    failed,
    session_changed,
};

struct ReadPlanResult {
    ReadPlanStatus status = ReadPlanStatus::invalid;
    SessionIdentity session;
    std::vector<ReadItemResult> items;
};

}  // namespace afg::memory
