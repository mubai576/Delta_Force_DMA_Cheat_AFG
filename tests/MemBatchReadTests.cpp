#include "../Memory/MemBatchRead.h"

#include <cstdint>
#include <cstring>
#include <iostream>
#include <vector>

namespace {

int g_failures = 0;

void Check(bool condition, int line, const char* expression) {
    if (!condition) {
        std::cerr << "FAIL line " << line << ": " << expression << "\n";
        ++g_failures;
    }
}

#define CHECK(expression) Check((expression), __LINE__, #expression)

struct TestSpec {
    std::uint64_t addr;
    void* buf;
    std::uint32_t size;
};

bool BufferIs(const void* buffer, std::size_t size, std::uint8_t value) {
    const auto* bytes = static_cast<const std::uint8_t*>(buffer);
    for (std::size_t i = 0u; i < size; ++i) {
        if (bytes[i] != value) return false;
    }
    return true;
}

void TestBuildDirectItems() {
    std::uint8_t b0[8]{};
    std::uint8_t b1[4]{};
    std::uint8_t b2[16]{};
    TestSpec specs[5]{};
    specs[0] = { 0x1000ULL, b0, sizeof(b0) };
    specs[1] = { 0ULL, b1, sizeof(b1) };
    specs[2] = { 0x2000ULL, nullptr, sizeof(b1) };
    specs[3] = { 0x3000ULL, b1, 0u };
    specs[4] = { 0x4000ULL, b2, sizeof(b2) };

    std::vector<atk_chain::Item> items(1);
    std::vector<std::size_t> indices{ 99u };
    const mem_batch::MapResult mapped =
        mem_batch::BuildDirectItems(specs, 5u, &items, &indices);
    CHECK(mapped == mem_batch::MapResult::Ready);
    CHECK(items.size() == 2u);
    CHECK(indices.size() == 2u);
    CHECK(indices[0] == 0u && indices[1] == 4u);

    CHECK(items[0].baseAddress == 0x1000ULL);
    CHECK(items[0].flags == atk_chain::kFlagVirtual);
    CHECK(items[0].hopCount == 0u);
    CHECK(items[0].finalOffset == 0);
    CHECK(items[0].finalLength == sizeof(b0));
    CHECK(items[0].outputBuffer == b0);
    CHECK(items[0].parentIndex == 0);
    CHECK(atk_chain::IsValidItem(items[0]));

    CHECK(items[1].baseAddress == 0x4000ULL);
    CHECK(items[1].flags == atk_chain::kFlagVirtual);
    CHECK(items[1].hopCount == 0u);
    CHECK(items[1].finalOffset == 0);
    CHECK(items[1].finalLength == sizeof(b2));
    CHECK(items[1].outputBuffer == b2);
    CHECK(atk_chain::IsValidItem(items[1]));

    // All-invalid batches are reported separately so callers can skip I/O.
    TestSpec invalid[2] = {
        { 0ULL, b0, sizeof(b0) },
        { 0x1000ULL, nullptr, sizeof(b0) },
    };
    items.push_back(atk_chain::Item{});
    indices.push_back(0u);
    CHECK(mem_batch::BuildDirectItems(invalid, 2u, &items, &indices) ==
          mem_batch::MapResult::NoReadableSpecs);
    CHECK(items.empty() && indices.empty());

    CHECK(mem_batch::BuildDirectItems<TestSpec>(nullptr, 3u, &items, &indices) ==
          mem_batch::MapResult::NoReadableSpecs);
    CHECK(items.empty() && indices.empty());
    CHECK(mem_batch::BuildDirectItems(specs, 0u, &items, &indices) ==
          mem_batch::MapResult::NoReadableSpecs);
}

void TestBuildFallbacks() {
    std::uint8_t small[8]{};
    std::vector<std::uint8_t> oversized(atk_chain::kMaxFinalBytes + 1u);
    TestSpec specs[2] = {
        { 0x1000ULL, small, sizeof(small) },
        { 0x2000ULL, oversized.data(),
          static_cast<std::uint32_t>(oversized.size()) },
    };

    std::vector<atk_chain::Item> items;
    std::vector<std::size_t> indices;
    CHECK(mem_batch::BuildDirectItems(specs, 2u, &items, &indices) ==
          mem_batch::MapResult::NeedsVmmFallback);
    CHECK(items.empty() && indices.empty());

    std::vector<std::uint8_t> exact(atk_chain::kMaxFinalBytes);
    TestSpec maxSpec = {
        0x3000ULL,
        exact.data(),
        static_cast<std::uint32_t>(exact.size()),
    };
    CHECK(mem_batch::BuildDirectItems(&maxSpec, 1u, &items, &indices) ==
          mem_batch::MapResult::Ready);
    CHECK(items.size() == 1u && indices.size() == 1u);
    CHECK(items.size() == 1u &&
          items[0].finalLength == atk_chain::kMaxFinalBytes);

    TestSpec valid = { 0x1000ULL, small, sizeof(small) };
    CHECK(mem_batch::BuildDirectItems(&valid, 1u, nullptr, &indices) ==
          mem_batch::MapResult::NeedsVmmFallback);
    CHECK(mem_batch::BuildDirectItems(&valid, 1u, &items, nullptr) ==
          mem_batch::MapResult::NeedsVmmFallback);
}

void TestApplyDirectResults() {
    std::uint8_t b0[8];
    std::uint8_t b1[4];
    std::uint8_t b2[16];
    std::uint8_t skipped[4];
    std::memset(b0, 0xAA, sizeof(b0));
    std::memset(b1, 0xBB, sizeof(b1));
    std::memset(b2, 0xCC, sizeof(b2));
    std::memset(skipped, 0xDD, sizeof(skipped));

    TestSpec specs[4] = {
        { 0x1000ULL, b0, sizeof(b0) },
        { 0ULL, skipped, sizeof(skipped) },
        { 0x2000ULL, b1, sizeof(b1) },
        { 0x3000ULL, b2, sizeof(b2) },
    };
    std::vector<atk_chain::Item> items;
    std::vector<std::size_t> indices;
    CHECK(mem_batch::BuildDirectItems(specs, 4u, &items, &indices) ==
          mem_batch::MapResult::Ready);
    CHECK(items.size() == 3u && indices.size() == 3u);

    std::vector<atk_chain::Result> results(3u);
    results[0].status = atk_chain::kStatusOk;
    results[0].bytesRead = static_cast<std::uint32_t>(sizeof(b0));
    results[1].status = atk_chain::kStatusXlateFailed;
    results[2].status = atk_chain::kStatusOk;
    results[2].bytesRead = static_cast<std::uint32_t>(sizeof(b2));

    bool ok[4] = { false, false, false, false };
    CHECK(!mem_batch::ApplyDirectResults(
        specs, 4u, indices, items, results, ok));
    CHECK(ok[0]);
    CHECK(!ok[1]);
    CHECK(!ok[2]);
    CHECK(ok[3]);
    CHECK(BufferIs(b0, sizeof(b0), 0xAA));
    CHECK(BufferIs(b1, sizeof(b1), 0x00));
    CHECK(BufferIs(b2, sizeof(b2), 0xCC));
    CHECK(BufferIs(skipped, sizeof(skipped), 0xDD));

    // A status=ok result with a short byte count must still fail and zero.
    std::memset(b0, 0x11, sizeof(b0));
    std::memset(b1, 0x22, sizeof(b1));
    std::vector<atk_chain::Result> shortRead = results;
    shortRead[0].bytesRead = static_cast<std::uint32_t>(sizeof(b0) - 1u);
    shortRead[1].status = atk_chain::kStatusOk;
    shortRead[1].bytesRead = static_cast<std::uint32_t>(sizeof(b1));
    bool okShort[4] = { true, true, true, true };
    CHECK(!mem_batch::ApplyDirectResults(
        specs, 4u, indices, items, shortRead, okShort));
    CHECK(!okShort[0]);
    CHECK(okShort[2]);
    CHECK(BufferIs(b0, sizeof(b0), 0x00));
    CHECK(BufferIs(b1, sizeof(b1), 0x22));

    // ok == nullptr still reports overall success and zeroes failed items.
    std::memset(b0, 0x33, sizeof(b0));
    CHECK(mem_batch::ApplyDirectResults(
        specs, 4u, indices, items, results, nullptr) == false);
    CHECK(BufferIs(b0, sizeof(b0), 0x33));
    std::memset(b1, 0x44, sizeof(b1));
    CHECK(mem_batch::ApplyDirectResults(
        specs, 4u, indices, items, results, nullptr) == false);
    CHECK(BufferIs(b1, sizeof(b1), 0x00));
    shortRead[0].bytesRead = static_cast<std::uint32_t>(sizeof(b0));
    shortRead[1].status = atk_chain::kStatusOk;
    shortRead[1].bytesRead = static_cast<std::uint32_t>(sizeof(b1));
    CHECK(mem_batch::ApplyDirectResults(
        specs, 4u, indices, items, shortRead, nullptr) == true);

    // Malformed inputs are rejected before any buffer is modified.
    std::memset(b0, 0x55, sizeof(b0));
    std::vector<atk_chain::Result> tooFew(2u);
    CHECK(!mem_batch::ApplyDirectResults(
        specs, 4u, indices, items, tooFew, ok));
    CHECK(BufferIs(b0, sizeof(b0), 0x55));
    CHECK(!mem_batch::ApplyDirectResults<TestSpec>(
        nullptr, 4u, indices, items, results, ok));
    CHECK(BufferIs(b0, sizeof(b0), 0x55));
    CHECK(BufferIs(skipped, sizeof(skipped), 0xDD));

    std::vector<std::size_t> badIndices = indices;
    badIndices[0] = 4u;
    CHECK(!mem_batch::ApplyDirectResults(
        specs, 4u, badIndices, items, results, ok));
    CHECK(BufferIs(b0, sizeof(b0), 0x55));
    CHECK(BufferIs(skipped, sizeof(skipped), 0xDD));

    std::vector<std::size_t> duplicateIndices = indices;
    duplicateIndices[0] = duplicateIndices[1];
    CHECK(!mem_batch::ApplyDirectResults(
        specs, 4u, duplicateIndices, items, results, ok));
    CHECK(BufferIs(b0, sizeof(b0), 0x55));
    CHECK(BufferIs(skipped, sizeof(skipped), 0xDD));
}

}  // namespace

int main() {
    TestBuildDirectItems();
    TestBuildFallbacks();
    TestApplyDirectResults();
    if (g_failures != 0) {
        std::cerr << g_failures << " failure(s)\n";
        return 1;
    }
    std::cout << "MemBatchReadTests passed\n";
    return 0;
}
