#pragma once

#include "ReadPlan.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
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

struct RequestIndexEntry {
    RequestId id = 0;
    std::size_t flat_index = 0;
    std::size_t round_index = 0;
};

inline const RequestIndexEntry* find_request_index(
    const std::vector<RequestIndexEntry>& entries,
    RequestId id) noexcept {
    const auto found = std::lower_bound(
        entries.begin(),
        entries.end(),
        id,
        [](const RequestIndexEntry& entry, RequestId value) {
            return entry.id < value;
        });
    return found != entries.end() && found->id == id ? &*found : nullptr;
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

    output.metrics.requests = static_cast<std::uint32_t>(total_requests);
    output.items.resize(total_requests);
    std::vector<const ReadRequest*> flat_requests;
    std::vector<detail::RequestIndexEntry> request_index;
    flat_requests.reserve(total_requests);
    request_index.reserve(total_requests);

    bool valid_plan = true;
    std::size_t flat_index = 0;
    std::size_t round_index = 0;
    for (const auto& round : plan.rounds) {
        if (round.requests.empty()) {
            valid_plan = false;
            break;
        }
        for (const auto& request : round.requests) {
            flat_requests.push_back(&request);
            auto& item = output.items[flat_index];
            item.id = request.id;
            output.metrics.requested_bytes += request.size;
            request_index.push_back(detail::RequestIndexEntry{
                request.id,
                flat_index,
                round_index,
            });
            ++flat_index;
        }
        ++round_index;
    }

    if (valid_plan) {
        std::sort(
            request_index.begin(),
            request_index.end(),
            [](const detail::RequestIndexEntry& left,
               const detail::RequestIndexEntry& right) {
                return left.id < right.id;
            });
        for (std::size_t index = 1; index < request_index.size(); ++index) {
            if (request_index[index - 1].id == request_index[index].id) {
                valid_plan = false;
                break;
            }
        }
    }

    if (valid_plan) {
        for (const auto& entry : request_index) {
            const auto& request = *flat_requests[entry.flat_index];
            bool request_valid =
                request.id != 0 &&
                request.destination != nullptr &&
                request.size != 0;
            if (request_valid && request.derive_address) {
                const auto* source = detail::find_request_index(
                    request_index, request.derived.source_id);
                request_valid =
                    source != nullptr &&
                    source->round_index < entry.round_index;
                if (request_valid) {
                    const auto& source_request =
                        *flat_requests[source->flat_index];
                    request_valid =
                        request.derived.source_offset <= 7 &&
                        static_cast<std::size_t>(
                            request.derived.source_offset) + 8 <=
                            source_request.size;
                }
            } else if (request_valid) {
                request_valid = detail::absolute_address_valid(
                    request.address, request.size);
            }
            if (!request_valid) {
                valid_plan = false;
                break;
            }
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

    struct PendingRead {
        std::size_t item_index = 0;
        Address address = 0;
        std::uint32_t size = 0;
    };
    struct MergedSpan {
        RequestId id = 0;
        Address address = 0;
        std::uint32_t size = 0;
        std::size_t begin = 0;
        std::size_t end = 0;
        std::size_t staging_offset = 0;
        bool direct = false;
    };

    std::size_t round_flat_begin = 0;
    for (const auto& round : plan.rounds) {
        const std::size_t round_flat_end =
            round_flat_begin + round.requests.size();
        std::vector<PendingRead> pending;
        pending.reserve(round.requests.size());

        for (std::size_t item_index = round_flat_begin;
             item_index < round_flat_end;
             ++item_index) {
            const auto& request = *flat_requests[item_index];
            auto& item = output.items[item_index];
            if (request.failure_fill == FailureFill::zero) {
                detail::zero_destination(request);
            }

            Address resolved = request.address;
            bool address_ok = !request.derive_address;
            if (request.derive_address) {
                const auto* source = detail::find_request_index(
                    request_index, request.derived.source_id);
                if (source != nullptr) {
                    const auto& source_item =
                        output.items[source->flat_index];
                    const auto& source_request =
                        *flat_requests[source->flat_index];
                    if (source_item.completed() &&
                        static_cast<std::size_t>(
                            request.derived.source_offset) + 8 <=
                            source_item.bytes_read) {
                        const Address pointer = detail::load_u64(
                            source_request.destination +
                            request.derived.source_offset);
                        address_ok = detail::add_signed(
                            pointer, request.derived.addend, resolved) &&
                            detail::absolute_address_valid(
                                resolved, request.size);
                    }
                }
            }

            if (!address_ok) {
                item.status = request.derive_address
                    ? ReadItemStatus::dependency_unavailable
                    : ReadItemStatus::invalid_request;
                detail::zero_destination(request);
                continue;
            }

            pending.push_back(PendingRead{
                item_index,
                resolved,
                request.size,
            });
        }
        round_flat_begin = round_flat_end;

        if (pending.empty()) {
            continue;
        }

        std::sort(
            pending.begin(),
            pending.end(),
            [](const PendingRead& left, const PendingRead& right) {
                if (left.address != right.address) {
                    return left.address < right.address;
                }
                return left.item_index < right.item_index;
            });

        constexpr std::uint64_t kMaxMergedReadBytes = 256;
        constexpr Address kPageSize = 0x1000;
        constexpr Address kPageMask = kPageSize - 1;
        std::vector<MergedSpan> spans;
        spans.reserve(pending.size());
        for (std::size_t begin = 0; begin < pending.size();) {
            const Address span_start = pending[begin].address;
            const Address page_end =
                (span_start & ~kPageMask) + kPageSize;
            std::uint64_t span_end =
                span_start + pending[begin].size;
            std::size_t end = begin + 1;
            // Never turn two independently valid requests into one span that
            // crosses a page boundary: one unmapped tail page would otherwise
            // fail (or be zero-filled) for a request on the mapped prefix.
            while (span_end <= page_end && end < pending.size()) {
                const auto& next = pending[end];
                if (next.address > span_end) {
                    break;
                }
                const std::uint64_t next_end =
                    next.address + next.size;
                if (next_end > page_end) {
                    break;
                }
                const std::uint64_t merged_end =
                    (std::max)(span_end, next_end);
                if (merged_end - span_start > kMaxMergedReadBytes) {
                    break;
                }
                span_end = merged_end;
                ++end;
            }
            spans.push_back(MergedSpan{
                flat_requests[pending[begin].item_index]->id,
                span_start,
                static_cast<std::uint32_t>(span_end - span_start),
                begin,
                end,
                0,
                end - begin == 1,
            });
            begin = end;
        }

        std::size_t staging_size = 0;
        for (auto& span : spans) {
            if (span.direct) {
                continue;
            }
            span.staging_offset = staging_size;
            staging_size += span.size;
        }
        std::vector<std::uint8_t> staging(staging_size);

        std::vector<ConcreteReadRequest> concrete;
        concrete.reserve(spans.size());
        for (const auto& span : spans) {
            std::uint8_t* destination = nullptr;
            if (span.direct) {
                destination = flat_requests[
                    pending[span.begin].item_index]->destination;
            } else {
                destination = staging.data() + span.staging_offset;
            }
            concrete.push_back(ConcreteReadRequest{
                span.id,
                span.address,
                destination,
                span.size,
            });
            output.metrics.issued_bytes += span.size;
        }
        output.metrics.issued_requests +=
            static_cast<std::uint32_t>(concrete.size());
        ++output.metrics.batches;

        std::vector<ConcreteReadResult> concrete_results;
        const bool transport_ok =
            batch_reader(concrete, concrete_results) &&
            concrete_results.size() == concrete.size();
        for (std::size_t span_index = 0;
             span_index < spans.size();
             ++span_index) {
            const auto& span = spans[span_index];
            const auto result = transport_ok
                ? concrete_results[span_index]
                : ConcreteReadResult{};
            const bool full = transport_ok && result.completed &&
                result.bytes_read >= span.size;
            const bool incomplete_full_span =
                transport_ok && !result.completed &&
                result.bytes_read >= span.size;
            const std::uint32_t available = full
                ? span.size
                : (transport_ok
                    ? (std::min)(result.bytes_read, span.size)
                    : 0u);

            for (std::size_t pending_index = span.begin;
                 pending_index < span.end;
                 ++pending_index) {
                const auto& pending_read = pending[pending_index];
                auto& item = output.items[pending_read.item_index];
                const auto& request =
                    *flat_requests[pending_read.item_index];
                const std::uint64_t member_offset =
                    request.address - span.address;

                if (full) {
                    if (!span.direct) {
                        std::memcpy(
                            request.destination,
                            staging.data() + span.staging_offset +
                                static_cast<std::size_t>(member_offset),
                            request.size);
                    }
                    item.status = ReadItemStatus::completed;
                    item.bytes_read = request.size;
                    continue;
                }

                const std::uint32_t bytes =
                    member_offset >= available
                        ? 0u
                        : (std::min)(
                            request.size,
                            available -
                                static_cast<std::uint32_t>(member_offset));
                item.bytes_read = bytes;
                // A coalesced member can be fully covered by a shorter span.
                // When the backend returned the whole span but still marked
                // it incomplete, keep the direct-read contract and report
                // partial instead of upgrading it to completed.
                if (!span.direct && bytes == request.size &&
                    !incomplete_full_span) {
                    std::memcpy(
                        request.destination,
                        staging.data() + span.staging_offset +
                            static_cast<std::size_t>(member_offset),
                        request.size);
                    item.status = ReadItemStatus::completed;
                    continue;
                }
                if (bytes > 0) {
                    item.status = ReadItemStatus::partial;
                    if (!span.direct) {
                        std::memcpy(
                            request.destination,
                            staging.data() + span.staging_offset +
                                static_cast<std::size_t>(member_offset),
                            bytes);
                    }
                    if (request.failure_fill == FailureFill::zero &&
                        bytes < request.size) {
                        std::memset(
                            request.destination + bytes,
                            0,
                            request.size - bytes);
                    }
                } else {
                    item.status = ReadItemStatus::failed;
                    detail::zero_destination(request);
                }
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
            for (std::size_t remaining = round_flat_end;
                 remaining < output.items.size();
                 ++remaining) {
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
