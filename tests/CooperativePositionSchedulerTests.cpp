#include "../Read/Positions.cpp"

#include <atomic>
#include <chrono>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace scheduler_test {

struct State {
    bool atkAvailable = true;
    bool failNextAtkBatch = false;
    int atkBatchCalls = 0;
    int memReadCalls = 0;
    std::vector<atk_chain::Item> lastItems;
};

State& GetState() {
    static State state;
    return state;
}

void Reset(bool atkAvailable) {
    State& state = GetState();
    state.atkAvailable = atkAvailable;
    state.failNextAtkBatch = false;
    state.atkBatchCalls = 0;
    state.memReadCalls = 0;
    state.lastItems.clear();
    for (auto& context : GamePositions::CooperativeDecodeContexts()) {
        context.cache.ClearAll();
        context.cache.pinned_bases.clear();
    }
}

void FillBuffer(void* output, std::size_t size, std::uint8_t seed) {
    if (!output) return;
    auto* bytes = static_cast<std::uint8_t*>(output);
    for (std::size_t i = 0; i < size; ++i) {
        bytes[i] = static_cast<std::uint8_t>(seed + i * 13u);
    }
}

}  // namespace scheduler_test

namespace mem {

bool Read(uintptr_t address, void* buffer, std::size_t size) {
    scheduler_test::State& state = scheduler_test::GetState();
    ++state.memReadCalls;
    scheduler_test::FillBuffer(
        buffer, size,
        static_cast<std::uint8_t>(0x30u + (address & 0x0Fu)));
    return true;
}

bool ReadBatchChecked(ReadSpec* specs, std::size_t count, bool* ok) {
    if (!specs || !ok) return false;
    for (std::size_t i = 0; i < count; ++i) {
        ok[i] = specs[i].buf && specs[i].size != 0u &&
                Read(specs[i].addr, specs[i].buf, specs[i].size);
    }
    return true;
}

bool UseAtk() {
    return scheduler_test::GetState().atkAvailable;
}

std::uint64_t ReaderIdentity() {
    return 0;
}

bool IsValidPointer(std::uint64_t pointer) {
    return pointer >= 0x10000ULL;
}

}  // namespace mem

namespace atk_chain {

bool Available() {
    return scheduler_test::GetState().atkAvailable;
}

bool ReadBatch(Item* items, std::size_t count, Result* results) {
    if (!items || !results) return false;
    scheduler_test::State& state = scheduler_test::GetState();
    ++state.atkBatchCalls;
    if (state.failNextAtkBatch) {
        state.failNextAtkBatch = false;
        return false;
    }
    state.lastItems.assign(items, items + count);
    for (std::size_t i = 0; i < count; ++i) {
        Result& result = results[i];
        result = Result{};
        result.status = kStatusOk;
        result.bytesRead = items[i].finalLength;
        if (HasParent(items[i])) {
            const auto parent =
                static_cast<std::size_t>(items[i].parentIndex);
            result.resolvedAddress =
                parent < i ? results[parent].resolvedAddress + 0x20u : 0u;
        } else {
            result.resolvedAddress = items[i].baseAddress;
        }
        if (items[i].finalLength != 0u && items[i].outputBuffer) {
            scheduler_test::FillBuffer(
                items[i].outputBuffer, items[i].finalLength,
                static_cast<std::uint8_t>(0x80u + i));
        }
    }
    return true;
}

bool ReadBatchCoalesced(Item* items, std::size_t count, Result* results) {
    return ReadBatch(items, count, results);
}

}  // namespace atk_chain

namespace position_capture {

bool ReadComponentFromCapture(std::uint64_t, std::uint32_t, std::uint64_t,
                              std::uint64_t, FVector&) {
    return false;
}

void NoteLocalFallback() {}
void SetAcquisitionAllowed(bool) {}
void OnWorldChanged(std::uint64_t) {}

}  // namespace position_capture

namespace atk_xstate {

bool ProbeEpt(std::uint32_t, std::uint64_t, std::uint32_t, std::uint32_t,
              std::vector<Candidate>*, ProbeSummary*) {
    return false;
}

bool ProbeRunningOnly(std::uint32_t, std::uint32_t,
                      std::vector<Candidate>*, ProbeSummary*) {
    return false;
}

bool ProbeFullScan(std::uint32_t, std::uint32_t,
                   std::vector<Candidate>*, ProbeSummary*) {
    return false;
}

}  // namespace atk_xstate

Offset Off;
菜单开关 开关;

namespace GData {
std::atomic<std::uint64_t> APawn{0};
}

namespace {

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::cerr << "  CHECK failed: " #condition " (line " << __LINE__ << ")\n"; \
        return false; \
    } \
} while (false)

bool TestSingleBatchAndDedup() {
    scheduler_test::Reset(true);
    std::array<std::uint8_t, 8> first{};
    std::array<std::uint8_t, 8> second{};
    std::array<std::uint8_t, 8> third{};
    bool okFirst = false, okSecond = false, okThird = false;

    GamePositions::RunCooperativePositionDecode(
        3u, [&](std::size_t task) {
            if (task == 0u) {
                okFirst = GamePositions::ReadDecodeMemory(
                    0x10000ULL, first.data(), first.size());
            } else if (task == 1u) {
                okSecond = GamePositions::ReadDecodeMemory(
                    0x10000ULL, second.data(), second.size());
            } else {
                okThird = GamePositions::ReadDecodeMemory(
                    0x10000ULL, third.data(), third.size());
            }
        });

    const auto& state = scheduler_test::GetState();
    CHECK(okFirst && okSecond && okThird);
    CHECK(state.atkBatchCalls == 1);
    CHECK(state.lastItems.size() == 1u);
    CHECK(state.lastItems[0].finalLength == 0x400u);
    CHECK(first == second && second == third);
    return true;
}

bool TestMixedRequestMapping() {
    scheduler_test::Reset(true);
    std::array<std::uint8_t, 8> single{};
    std::array<std::uint8_t, 8> spanA{};
    std::array<std::uint8_t, 8> spanB{};
    std::array<std::uint8_t, 8> chainParent{};
    std::array<std::uint8_t, 8> chainChild{};
    std::array<bool, 2> spanOk{};
    std::array<atk_chain::Result, 2> chainResults{};
    bool singleOk = false;
    bool spansOk = false;
    bool chainsOk = false;

    GamePositions::RunCooperativePositionDecode(
        3u, [&](std::size_t task) {
            if (task == 0u) {
                singleOk = GamePositions::ReadDecodeMemory(
                    0x40000ULL, single.data(), single.size());
                return;
            }
            if (task == 1u) {
                mem::ReadSpec specs[2] = {
                    {0x50000ULL, spanA.data(),
                     static_cast<std::uint32_t>(spanA.size())},
                    {0x60000ULL, spanB.data(),
                     static_cast<std::uint32_t>(spanB.size())},
                };
                spansOk = GamePositions::CurrentDecodeContext().cache.io
                              ->ReadSpans(specs, 2u, spanOk.data());
                return;
            }
            atk_chain::Item items[2]{};
            items[0].baseAddress = 0x70000ULL;
            items[0].flags = atk_chain::kFlagVirtual;
            items[0].finalLength = static_cast<std::uint32_t>(
                chainParent.size());
            items[0].outputBuffer = chainParent.data();
            items[1].flags =
                atk_chain::kFlagVirtual | atk_chain::kFlagHasParent;
            items[1].parentIndex = 0;
            items[1].finalLength = static_cast<std::uint32_t>(
                chainChild.size());
            items[1].outputBuffer = chainChild.data();
            chainsOk = GamePositions::CurrentDecodeContext().cache.io
                           ->ReadChains(items, 2u, chainResults.data());
        });

    const auto& state = scheduler_test::GetState();
    CHECK(singleOk && spansOk && chainsOk);
    CHECK(state.atkBatchCalls == 1);
    CHECK(state.lastItems.size() == 5u);
    CHECK(state.lastItems[4].parentIndex == 3);
    CHECK(spanOk[0] && spanOk[1]);
    CHECK(chainResults[0].status == atk_chain::kStatusOk);
    CHECK(chainResults[0].resolvedAddress == 0x70000ULL);
    CHECK(chainResults[1].resolvedAddress == 0x70020ULL);
    CHECK(spanA != chainParent);
    return true;
}

bool TestTaskFanoutBeyondFiberLimit() {
    scheduler_test::Reset(true);
    constexpr std::size_t kTasks = 20u;
    std::array<std::uint8_t, kTasks> results{};

    GamePositions::RunCooperativePositionDecode(
        kTasks, [&](std::size_t task) {
            std::uint8_t value = 0;
            if (GamePositions::ReadDecodeMemory(
                    0x10000ULL + task * 0x1000ULL, &value,
                    sizeof(value))) {
                results[task] = value;
            }
        });

    const auto& state = scheduler_test::GetState();
    CHECK(state.atkBatchCalls == 2);
    for (std::size_t task = 0; task < kTasks; ++task) {
        CHECK(results[task] != 0u);
    }
    return true;
}

bool TestContextPersistsAcrossRounds() {
    scheduler_test::Reset(true);
    std::array<std::uint8_t, 8> first{};
    std::array<std::uint8_t, 8> second{};
    bool okFirst = false, okSecond = false;

    for (int round = 0; round < 2; ++round) {
        GamePositions::RunCooperativePositionDecode(
            2u, [&](std::size_t task) {
                if (task != 0u) return;
                if (round == 0) {
                    GamePositions::CurrentDecodeContext().cache.PinBlock(
                        0x90000ULL);
                }
                auto& out = round == 0 ? first : second;
                const bool ok = GamePositions::ReadDecodeMemory(
                    0x90000ULL, out.data(), out.size());
                if (round == 0) okFirst = ok;
                else okSecond = ok;
            });
    }

    const auto& state = scheduler_test::GetState();
    CHECK(okFirst && okSecond);
    CHECK(state.atkBatchCalls == 1);
    CHECK(first == second);
    return true;
}

bool TestVolatileCacheClearsAcrossRounds() {
    scheduler_test::Reset(true);
    std::array<std::uint8_t, 8> first{};
    std::array<std::uint8_t, 8> second{};
    bool okFirst = false, okSecond = false;

    for (int round = 0; round < 2; ++round) {
        GamePositions::RunCooperativePositionDecode(
            2u, [&](std::size_t task) {
                if (task != 0u) return;
                auto& out = round == 0 ? first : second;
                const bool ok = GamePositions::ReadDecodeMemory(
                    0xA0000ULL, out.data(), out.size());
                if (round == 0) okFirst = ok;
                else okSecond = ok;
            });
    }

    const auto& state = scheduler_test::GetState();
    CHECK(okFirst && okSecond);
    CHECK(state.atkBatchCalls == 2);
    CHECK(first == second);
    return true;
}

bool TestAtkFallback() {
    scheduler_test::Reset(false);
    std::array<std::uint8_t, 8> first{};
    std::array<std::uint8_t, 8> second{};
    bool okFirst = false, okSecond = false;

    GamePositions::RunCooperativePositionDecode(
        2u, [&](std::size_t task) {
            if (task == 0u) {
                okFirst = GamePositions::ReadDecodeMemory(
                    0x20000ULL, first.data(), first.size());
            } else {
                okSecond = GamePositions::ReadDecodeMemory(
                    0x30005ULL, second.data(), second.size());
            }
        });

    const auto& state = scheduler_test::GetState();
    CHECK(okFirst && okSecond);
    CHECK(state.atkBatchCalls == 0);
    CHECK(state.memReadCalls == 2);
    CHECK(first != second);
    return true;
}

bool TestAtkTransportFailureFallsBack() {
    scheduler_test::Reset(true);
    scheduler_test::GetState().failNextAtkBatch = true;
    std::array<std::uint8_t, 8> first{};
    std::array<std::uint8_t, 8> second{};
    bool okFirst = false, okSecond = false;

    GamePositions::RunCooperativePositionDecode(
        2u, [&](std::size_t task) {
            if (task == 0u) {
                okFirst = GamePositions::ReadDecodeMemory(
                    0x20000ULL, first.data(), first.size());
            } else {
                okSecond = GamePositions::ReadDecodeMemory(
                    0x30005ULL, second.data(), second.size());
            }
        });

    const auto& state = scheduler_test::GetState();
    CHECK(okFirst && okSecond);
    CHECK(state.atkBatchCalls == 1);
    CHECK(state.memReadCalls == 2);
    CHECK(first != second);
    return true;
}

bool TestExceptionIsolation() {
    scheduler_test::Reset(true);
    std::atomic<int> ran{0};
    GamePositions::RunCooperativePositionDecode(
        3u, [&](std::size_t task) {
            if (task == 0u) throw std::runtime_error("expected test failure");
            ++ran;
        });
    CHECK(ran.load() == 2);
    return true;
}

bool TestCooperativeDelay() {
    scheduler_test::Reset(true);
    std::atomic<bool> otherRan{false};
    bool observedOther = false;
    long long elapsedMs = 0;

    GamePositions::RunCooperativePositionDecode(
        2u, [&](std::size_t task) {
            if (task == 1u) {
                otherRan.store(true);
                return;
            }
            const auto start = std::chrono::steady_clock::now();
            GamePositions::CooperativeDelay(std::chrono::milliseconds(25));
            elapsedMs =
                std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now() - start)
                    .count();
            observedOther = otherRan.load();
        });

    CHECK(observedOther);
    CHECK(elapsedMs >= 15);
    return true;
}

}  // namespace

int main() {
    if (!TestSingleBatchAndDedup()) return 1;
    if (!TestMixedRequestMapping()) return 1;
    if (!TestTaskFanoutBeyondFiberLimit()) return 1;
    if (!TestContextPersistsAcrossRounds()) return 1;
    if (!TestVolatileCacheClearsAcrossRounds()) return 1;
    if (!TestAtkFallback()) return 1;
    if (!TestAtkTransportFailureFallsBack()) return 1;
    if (!TestExceptionIsolation()) return 1;
    if (!TestCooperativeDelay()) return 1;
    std::cout << "CooperativePositionSchedulerTests: all checks passed\n";
    return 0;
}
