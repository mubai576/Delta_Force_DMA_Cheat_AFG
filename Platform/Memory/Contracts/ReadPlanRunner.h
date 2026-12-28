#pragma once

#include "ReadPlan.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <unordered_map>
#include <utility>
#include <vector>

// 后端无关的读取计划执行器：先完整校验计划，再按轮次调用批量读取回调，
// 并在关键边界复核会话身份，避免进程或模块切换后继续使用旧地址。
namespace afg::memory {

struct ConcreteReadRequest {
    RequestId id = 0;
    Address address = 0;
    std::uint8_t* destination = nullptr;
    std::uint32_t size = 0;
};

struct ConcreteReadResult {
    bool completed = false;
    std::uint32_t bytes_read = 0;
};

using ConcreteBatchReader = std::function<bool(
    const std::vector<ConcreteReadRequest>&,
    std::vector<ConcreteReadResult>&)>;

using SessionCurrentCheck = std::function<bool(const SessionIdentity&)>;

namespace detail {

inline void zero_destination(const ReadRequest& request) noexcept {
    if (request.failure_fill == FailureFill::zero &&
        request.destination != nullptr && request.size != 0) {
        std::memset(request.destination, 0, request.size);
    }
}

inline bool absolute_address_valid(Address address, std::uint32_t size) noexcept {
    if (address < kMinimumAddress || address > kMaximumAddress || size == 0) {
        return false;
    }
    return static_cast<Address>(size - 1) <= kMaximumAddress - address;
}

inline bool add_signed(Address base, std::int64_t addend, Address& result) noexcept {
    if (addend >= 0) {
        const auto delta = static_cast<Address>(addend);
        if (base > (std::numeric_limits<Address>::max)() - delta) {
            return false;
        }
        result = base + delta;
        return true;
    }
    const auto magnitude =
        static_cast<Address>(-(addend + 1)) + static_cast<Address>(1);
    if (base < magnitude) {
        return false;
    }
    result = base - magnitude;
    return true;
}

inline Address load_u64(const std::uint8_t* source) noexcept {
    Address value = 0;
    std::memcpy(&value, source, sizeof(value));
    return value;
}

}  // namespace detail

// 执行整份读取计划。batch_reader 只负责把一轮具体地址交给设备并返回逐项结果；
// 地址派生、缓冲区清零、依赖传播和最终状态汇总都在这里统一处理。
inline ReadPlanResult execute_read_plan(
    const ReadPlan& plan,
    const SessionIdentity& initial_session,
    const SessionCurrentCheck& session_current,
    const ConcreteBatchReader& batch_reader) {
    ReadPlanResult output;
    output.session = initial_session;
    if (!initial_session.valid() || !session_current || !batch_reader) {
        return output;
    }

    std::size_t total_requests = 0;
    for (const auto& round : plan.rounds) {
        total_requests += round.requests.size();
    }
    if (total_requests == 0) {
        return output;
    }

    output.items.resize(total_requests);
    std::vector<const ReadRequest*> flat_requests;
    flat_requests.reserve(total_requests);
    std::unordered_map<RequestId, std::size_t> ids;
    std::unordered_map<RequestId, std::size_t> earlier_ids;
    ids.reserve(total_requests);
    earlier_ids.reserve(total_requests);

    bool valid_plan = true;
    std::size_t flat_index = 0;
    for (const auto& round : plan.rounds) {
        if (round.requests.empty()) {
            valid_plan = false;
            break;
        }
        for (const auto& request : round.requests) {
            flat_requests.push_back(&request);
            auto& item = output.items[flat_index];
            item.id = request.id;
            bool request_valid =
                request.id != 0 &&
                request.destination != nullptr &&
                request.size != 0 &&
                ids.find(request.id) == ids.end();

            if (request_valid && request.derive_address) {
                const auto source = earlier_ids.find(request.derived.source_id);
                request_valid = source != earlier_ids.end();
                if (request_valid) {
                    const auto& source_request = *flat_requests[source->second];
                    request_valid =
                        request.derived.source_offset <= 7 &&
                        static_cast<std::size_t>(request.derived.source_offset) + 8 <=
                            source_request.size;
                }
            } else if (request_valid) {
                request_valid = detail::absolute_address_valid(
                    request.address, request.size);
            }

            if (!request_valid) {
                valid_plan = false;
            } else {
                ids.emplace(request.id, flat_index);
            }
            ++flat_index;
        }
        if (!valid_plan) {
            break;
        }
        for (const auto& request : round.requests) {
            earlier_ids.emplace(request.id, ids.at(request.id));
        }
    }

    if (!valid_plan) {
        output.status = ReadPlanStatus::invalid;
        return output;
    }
    if (!session_current(initial_session)) {
        output.status = ReadPlanStatus::session_changed;
        for (auto& item : output.items) {
            item.status = ReadItemStatus::session_changed;
        }
        return output;
    }

    flat_index = 0;
    for (const auto& round : plan.rounds) {
        std::vector<ConcreteReadRequest> concrete;
        std::vector<std::size_t> concrete_flat_indices;
        concrete.reserve(round.requests.size());
        concrete_flat_indices.reserve(round.requests.size());

        for (const auto& request : round.requests) {
            auto& item = output.items[flat_index];
            const auto* request_ptr = flat_requests[flat_index];
            if (request.failure_fill == FailureFill::zero) {
                detail::zero_destination(*request_ptr);
            }

            Address resolved = request.address;
            bool address_ok = !request.derive_address;
            if (request.derive_address) {
                const auto source_index = ids.at(request.derived.source_id);
                const auto& source_item = output.items[source_index];
                const auto* source_request = flat_requests[source_index];
                if (source_item.completed() &&
                    static_cast<std::size_t>(request.derived.source_offset) + 8 <=
                        source_item.bytes_read) {
                    const Address pointer = detail::load_u64(
                        source_request->destination + request.derived.source_offset);
                    address_ok = detail::add_signed(
                        pointer, request.derived.addend, resolved) &&
                        detail::absolute_address_valid(resolved, request.size);
                }
            }

            if (!address_ok) {
                item.status = request.derive_address
                    ? ReadItemStatus::dependency_unavailable
                    : ReadItemStatus::invalid_request;
                detail::zero_destination(*request_ptr);
                ++flat_index;
                continue;
            }

            concrete.push_back(ConcreteReadRequest{
                request.id,
                resolved,
                request.destination,
                request.size,
            });
            concrete_flat_indices.push_back(flat_index);
            ++flat_index;
        }

        if (concrete.empty()) {
            continue;
        }

        std::vector<ConcreteReadResult> concrete_results;
        const bool transport_ok =
            batch_reader(concrete, concrete_results) &&
            concrete_results.size() == concrete.size();
        for (std::size_t index = 0; index < concrete.size(); ++index) {
            const std::size_t item_index = concrete_flat_indices[index];
            auto& item = output.items[item_index];
            const auto* request = flat_requests[item_index];
            const auto& concrete_item = concrete[index];
            const auto result = transport_ok
                ? concrete_results[index]
                : ConcreteReadResult{};
            if (transport_ok && result.completed &&
                result.bytes_read >= concrete_item.size) {
                item.status = ReadItemStatus::completed;
                item.bytes_read = concrete_item.size;
                continue;
            }

            const auto bytes = (std::min)(result.bytes_read, concrete_item.size);
            item.bytes_read = bytes;
            if (bytes > 0) {
                item.status = ReadItemStatus::partial;
                if (request->failure_fill == FailureFill::zero) {
                    std::memset(
                        concrete_item.destination + bytes,
                        0,
                        concrete_item.size - bytes);
                }
            } else {
                item.status = ReadItemStatus::failed;
                detail::zero_destination(*request);
            }
        }

        if (!session_current(initial_session)) {
            output.status = ReadPlanStatus::session_changed;
            for (auto& item : output.items) {
                if (!item.completed()) {
                    item.status = ReadItemStatus::session_changed;
                }
            }
            return output;
        }
        if (!transport_ok) {
            for (std::size_t remaining = flat_index;
                 remaining < output.items.size(); ++remaining) {
                auto& item = output.items[remaining];
                const auto* request = flat_requests[remaining];
                item.status = request->derive_address
                    ? ReadItemStatus::dependency_unavailable
                    : ReadItemStatus::failed;
                detail::zero_destination(*request);
            }
            output.status = ReadPlanStatus::failed;
            return output;
        }
    }

    bool required_failed = false;
    bool any_not_completed = false;
    flat_index = 0;
    for (const auto& round : plan.rounds) {
        for (const auto& request : round.requests) {
            const auto& item = output.items[flat_index];
            if (!item.completed()) {
                any_not_completed = true;
                if (request.requirement == ReadRequirement::required) {
                    required_failed = true;
                }
            }
            ++flat_index;
        }
    }
    output.status = required_failed
        ? ReadPlanStatus::failed
        : (any_not_completed ? ReadPlanStatus::partial : ReadPlanStatus::ok);
    return output;
}

}  // namespace afg::memory
