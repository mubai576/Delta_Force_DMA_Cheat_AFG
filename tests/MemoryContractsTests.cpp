#include "../Platform/Memory/Contracts/MemorySession.h"
#include "../Platform/Memory/Contracts/ReadPlanRunner.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <utility>
#include <vector>

namespace {

using namespace afg::memory;

int g_failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        std::printf("[FAIL] %s\n", message);
        ++g_failures;
    }
}

ReadRequest absolute_request(
    RequestId id,
    Address address,
    std::uint8_t* destination,
    std::uint32_t size,
    ReadRequirement requirement = ReadRequirement::required,
    FailureFill fill = FailureFill::none) {
    ReadRequest request;
    request.id = id;
    request.address = address;
    request.destination = destination;
    request.size = size;
    request.requirement = requirement;
    request.failure_fill = fill;
    return request;
}

ReadRequest derived_request(
    RequestId id,
    RequestId source,
    std::uint8_t source_offset,
    std::int64_t addend,
    std::uint8_t* destination,
    std::uint32_t size,
    ReadRequirement requirement = ReadRequirement::required,
    FailureFill fill = FailureFill::none) {
    ReadRequest request;
    request.id = id;
    request.derive_address = true;
    request.derived = DerivedAddress{source, source_offset, addend};
    request.destination = destination;
    request.size = size;
    request.requirement = requirement;
    request.failure_fill = fill;
    return request;
}

class FakeMemorySession final : public MemorySession {
public:
    struct Block {
        std::array<std::uint8_t, 32> bytes{};
        std::uint32_t available = 0;
    };

    mutable SessionIdentity identity_{11, 22, 0x100000};
    std::map<Address, Block> blocks;
    bool session_valid = true;
    bool transport_ok = true;
    mutable bool change_session_after_batch = false;
    mutable int batch_calls = 0;
    mutable std::vector<std::vector<Address>> requested_addresses;

    SessionIdentity identity() const override {
        return identity_;
    }

    bool is_current(const SessionIdentity& expected) const override {
        return session_valid && identity_ == expected;
    }

    MemoryCapabilities capabilities() const override {
        MemoryCapabilities result;
        result.batch_read = true;
        result.dependent_read = true;
        return result;
    }

    ReadPlanResult execute(const ReadPlan& plan) const override {
        return execute_read_plan(
            plan,
            identity(),
            [this](const SessionIdentity& expected) {
                return is_current(expected);
            },
            [this](
                const std::vector<ConcreteReadRequest>& requests,
                std::vector<ConcreteReadResult>& results) {
                ++batch_calls;
                std::vector<Address> addresses;
                for (const auto& request : requests) {
                    addresses.push_back(request.address);
                }
                requested_addresses.push_back(std::move(addresses));
                if (!transport_ok) {
                    results.assign(requests.size(), ConcreteReadResult{});
                    return false;
                }
                results.resize(requests.size());
                for (std::size_t index = 0; index < requests.size(); ++index) {
                    const auto& request = requests[index];
                    const auto found = blocks.find(request.address);
                    if (found == blocks.end() || found->second.available == 0) {
                        continue;
                    }
                    const auto bytes = (found->second.available < request.size)
                        ? found->second.available
                        : request.size;
                    std::memcpy(
                        request.destination,
                        found->second.bytes.data(),
                        bytes);
                    results[index].bytes_read = bytes;
                    results[index].completed = bytes == request.size;
                }
                if (change_session_after_batch) {
                    ++identity_.session;
                    change_session_after_batch = false;
                }
                return true;
            });
    }

    void set_block(Address address, const void* data, std::size_t size,
                   std::uint32_t available = 32) {
        Block& block = blocks[address];
        std::memcpy(block.bytes.data(), data, size);
        block.available = available;
    }
};

void test_flat_batch_success() {
    FakeMemorySession memory;
    const std::uint32_t first_value = 0x12345678;
    const std::uint64_t second_value = 0x1122334455667788ULL;
    memory.set_block(0x20000, &first_value, sizeof(first_value));
    memory.set_block(0x30000, &second_value, sizeof(second_value));

    std::uint32_t first{};
    std::uint64_t second{};
    ReadPlan plan;
    plan.rounds.push_back(ReadRound{{
        absolute_request(1, 0x20000, reinterpret_cast<std::uint8_t*>(&first),
            sizeof(first)),
        absolute_request(2, 0x30000, reinterpret_cast<std::uint8_t*>(&second),
            sizeof(second)),
    }});

    const auto result = memory.execute(plan);
    check(result.status == ReadPlanStatus::ok, "flat batch must complete");
    check(memory.batch_calls == 1, "flat batch must issue one backend batch");
    check(first == first_value && second == second_value,
        "flat batch copied incorrect bytes");
    check(result.items.size() == 2 && result.items[0].completed() &&
        result.items[1].completed(), "flat batch item results must complete");
}

void test_optional_failure_fill_and_status() {
    FakeMemorySession memory;
    const std::uint32_t value = 0xAABBCCDD;
    memory.set_block(0x20000, &value, sizeof(value));

    std::uint32_t completed_value = 0;
    std::array<std::uint8_t, 4> optional_bytes{0xAA, 0xAA, 0xAA, 0xAA};
    ReadPlan plan;
    plan.rounds.push_back(ReadRound{{
        absolute_request(1, 0x20000,
            reinterpret_cast<std::uint8_t*>(&completed_value), sizeof(completed_value)),
        absolute_request(2, 0x90000, optional_bytes.data(),
            static_cast<std::uint32_t>(optional_bytes.size()),
            ReadRequirement::optional, FailureFill::zero),
    }});

    const auto result = memory.execute(plan);
    check(result.status == ReadPlanStatus::partial,
        "optional item failure must produce partial plan status");
    check(completed_value == value, "required item was not read");
    check(result.items[1].status == ReadItemStatus::failed,
        "missing optional item must report failed");
    check(optional_bytes[0] == 0 && optional_bytes[3] == 0,
        "zero fill did not clear failed optional destination");

    plan.rounds[0].requests[1].requirement = ReadRequirement::required;
    const auto required_failed = memory.execute(plan);
    check(required_failed.status == ReadPlanStatus::failed,
        "required item failure must fail the plan");
}

void test_partial_read_reports_partial() {
    FakeMemorySession memory;
    const std::array<std::uint8_t, 8> value{{1, 2, 3, 4, 5, 6, 7, 8}};
    memory.set_block(0x20000, value.data(), value.size(), 4);
    std::array<std::uint8_t, 8> bytes{{9, 9, 9, 9, 9, 9, 9, 9}};

    ReadPlan plan;
    plan.rounds.push_back(ReadRound{{
        absolute_request(1, 0x20000, bytes.data(),
            static_cast<std::uint32_t>(bytes.size()),
            ReadRequirement::optional, FailureFill::zero),
    }});
    const auto result = memory.execute(plan);
    check(result.status == ReadPlanStatus::partial,
        "partial bytes must not be reported as complete");
    check(result.items[0].status == ReadItemStatus::partial &&
        result.items[0].bytes_read == 4,
        "partial byte count was not preserved");
    check(bytes[0] == 1 && bytes[3] == 4 &&
        bytes[4] == 0 && bytes[7] == 0,
        "partial read must zero only the unfilled tail");
}

void test_derived_round_addresses() {
    FakeMemorySession memory;
    const Address pointer = 0x30000;
    const std::uint32_t target_value = 0x55667788;
    memory.set_block(0x20000, &pointer, sizeof(pointer));
    memory.set_block(0x30010, &target_value, sizeof(target_value));

    Address pointer_result = 0;
    std::uint32_t target_result = 0;
    ReadPlan plan;
    plan.rounds.push_back(ReadRound{{
        absolute_request(1, 0x20000,
            reinterpret_cast<std::uint8_t*>(&pointer_result), sizeof(pointer_result)),
    }});
    plan.rounds.push_back(ReadRound{{
        derived_request(2, 1, 0, 0x10,
            reinterpret_cast<std::uint8_t*>(&target_result), sizeof(target_result)),
    }});

    const auto result = memory.execute(plan);
    check(result.status == ReadPlanStatus::ok,
        "derived address plan must complete");
    check(pointer_result == pointer && target_result == target_value,
        "derived address resolved incorrect bytes");
    check(memory.batch_calls == 2,
        "dependent rounds must execute in separate backend batches");
    check(memory.requested_addresses[1][0] == 0x30010,
        "derived address did not use little-endian pointer and addend");
}

void test_failed_dependency_and_invalid_plan() {
    FakeMemorySession memory;
    std::uint8_t pointer_bytes[8]{};
    std::array<std::uint8_t, 4> derived_bytes{{1, 2, 3, 4}};
    ReadPlan plan;
    plan.rounds.push_back(ReadRound{{
        absolute_request(1, 0x20000, pointer_bytes, sizeof(pointer_bytes),
            ReadRequirement::optional, FailureFill::zero),
    }});
    plan.rounds.push_back(ReadRound{{
        derived_request(2, 1, 0, 0, derived_bytes.data(),
            static_cast<std::uint32_t>(derived_bytes.size()),
            ReadRequirement::optional, FailureFill::zero),
    }});
    const auto dependency_failed = memory.execute(plan);
    check(dependency_failed.status == ReadPlanStatus::partial,
        "optional failed dependency must produce partial status");
    check(dependency_failed.items[1].status ==
        ReadItemStatus::dependency_unavailable,
        "dependent request must report unavailable dependency");
    check(derived_bytes[0] == 0 && derived_bytes[3] == 0,
        "failed dependency did not zero optional destination");
    check(memory.batch_calls == 1 && memory.requested_addresses.size() == 1,
        "unavailable dependency must not issue its dependent backend read");

    memory.batch_calls = 0;
    std::uint32_t value{};
    ReadPlan invalid;
    invalid.rounds.push_back(ReadRound{{
        absolute_request(3, 0x20000,
            reinterpret_cast<std::uint8_t*>(&value), sizeof(value)),
        derived_request(4, 3, 0, 0,
            reinterpret_cast<std::uint8_t*>(&value), sizeof(value)),
    }});
    const auto invalid_result = memory.execute(invalid);
    check(invalid_result.status == ReadPlanStatus::invalid,
        "same-round dependency must be rejected");
    check(memory.batch_calls == 0,
        "invalid plan must not execute reads");
}

void test_session_change_and_transport_failure() {
    FakeMemorySession memory;
    const Address pointer = 0x30000;
    const std::uint32_t value = 42;
    memory.set_block(0x20000, &pointer, sizeof(pointer));
    memory.set_block(0x30000, &value, sizeof(value));
    Address pointer_result{};
    std::uint32_t target_result{};
    ReadPlan plan;
    plan.rounds.push_back(ReadRound{{
        absolute_request(1, 0x20000,
            reinterpret_cast<std::uint8_t*>(&pointer_result), sizeof(pointer_result)),
    }});
    plan.rounds.push_back(ReadRound{{
        derived_request(2, 1, 0, 0,
            reinterpret_cast<std::uint8_t*>(&target_result), sizeof(target_result)),
    }});

    memory.change_session_after_batch = true;
    const auto changed = memory.execute(plan);
    check(changed.status == ReadPlanStatus::session_changed,
        "session change during plan must invalidate the result");
    check(memory.batch_calls == 1,
        "session change must prevent subsequent rounds");
    check(changed.items[1].status == ReadItemStatus::session_changed,
        "unfinished items must report session change");

    memory.change_session_after_batch = false;
    memory.transport_ok = false;
    memory.batch_calls = 0;
    const auto failed = memory.execute(plan);
    check(failed.status == ReadPlanStatus::failed,
        "transport failure must fail the plan");
    check(memory.batch_calls == 1,
        "transport failure must stop further rounds");
    check(failed.items[0].status == ReadItemStatus::failed &&
        failed.items[1].status == ReadItemStatus::dependency_unavailable,
        "transport failure item statuses are incorrect");
}

}  // namespace

int main() {
    test_flat_batch_success();
    test_optional_failure_fill_and_status();
    test_partial_read_reports_partial();
    test_derived_round_addresses();
    test_failed_dependency_and_invalid_plan();
    test_session_change_and_transport_failure();

    if (g_failures == 0) {
        std::printf("PASS: memory batches, dependent rounds, statuses, fill and session invalidation\n");
        return 0;
    }
    std::printf("FAILED: %d memory contract checks\n", g_failures);
    return 1;
}
