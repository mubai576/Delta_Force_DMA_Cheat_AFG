#include "../Update/PickupBatch.h"

#include <iostream>

namespace {

int g_failures = 0;

void Check(bool condition, int line, const char* expression) {
    if (!condition) {
        std::cerr << "FAIL line " << line << ": " << expression << "\n";
        ++g_failures;
    }
}

#define CHECK(expression) Check((expression), __LINE__, #expression)

bool TestItemIdentity() {
    using namespace pickup_batch;
    CHECK(IsValidItemId(1u, 0u));
    CHECK(IsValidItemId(99u, kMaximumItemSequence - 1u));
    CHECK(!IsValidItemId(0u, 1u));
    CHECK(!IsValidItemId(1u, kMaximumItemSequence));
    CHECK(ComposeItemNumber(12u, 34u) == 120034u);

    CHECK(NormalizeItemCount(0u) == 1u);
    CHECK(NormalizeItemCount(1u) == 1u);
    CHECK(NormalizeItemCount(17u) == 17u);

    CHECK(IsValidGidPair(false, 0u, 0u));
    CHECK(IsValidGidPair(true, 7u, 7u));
    CHECK(!IsValidGidPair(true, 0u, 0u));
    CHECK(!IsValidGidPair(true, 7u, 0u));
    CHECK(!IsValidGidPair(true, 7u, 8u));
    return true;
}

bool TestRowMetadata() {
    using namespace pickup_batch;
    CHECK(IsValidRowMetadata(1, 0));
    CHECK(IsValidRowMetadata(6, 1000000000));
    CHECK(!IsValidRowMetadata(0, 100));
    CHECK(!IsValidRowMetadata(7, 100));
    CHECK(!IsValidRowMetadata(3, -1));
    CHECK(!IsValidRowMetadata(3, 1000000001));

    RowMetadata metadata{};
    CHECK(AcceptRowMetadata(true, true, 4, 12345, &metadata));
    CHECK(metadata.quality == 4 && metadata.price == 12345);
    CHECK(!AcceptRowMetadata(false, true, 4, 67890, &metadata));
    CHECK(metadata.quality == 4 && metadata.price == 12345);
    CHECK(!AcceptRowMetadata(true, false, 4, 67890, &metadata));
    CHECK(!AcceptRowMetadata(true, true, 0, 67890, &metadata));
    CHECK(metadata.quality == 4 && metadata.price == 12345);
    return true;
}

bool TestProtectedPointerCandidate() {
    using namespace pickup_batch;
    CHECK(CanTryPlaintextPointer(0x123456789ABC0800ULL));
    CHECK(PlaintextPointer(0x123456789ABC0800ULL) == 0x789ABC0800ULL);
    CHECK(CanTryPlaintextPointer(0x10000ULL));
    CHECK(!CanTryPlaintextPointer(0xFFF8ULL));
    CHECK(!CanTryPlaintextPointer(0x800000000000ULL));
    CHECK(!CanTryPlaintextPointer(0x123456789ABC0801ULL));
    CHECK(!CanTryPlaintextPointer(0u));

    const std::uint64_t decoded = 0x12345000ULL;
    std::uint64_t candidate = 0;
    CHECK(TryDecodedRowCandidate(0x1234ULL, decoded ^ 0x1234ULL,
                                 &candidate));
    CHECK(candidate == decoded);
    CHECK(!TryDecodedRowCandidate(decoded, 0u, &candidate));
    CHECK(!TryDecodedRowCandidate(0x1234ULL, 0x1234ULL, nullptr));
    return true;
}

bool TestRowCandidateSelection() {
    using namespace pickup_batch;
    const RowCandidateResult low =
        EvaluateRowColumns(true, 0x10000000ULL, true, true, 3, 100);
    const RowCandidateResult decoded =
        EvaluateRowColumns(true, 0x20000000ULL, true, true, 5, 200);
    const RowCandidateResult extra =
        EvaluateRowColumns(true, 0x30000000ULL, true, true, 4, 300);

    CHECK(low.valid && low.resolvedRow == 0x10000000ULL);
    CHECK(low.metadata.quality == 3 && low.metadata.price == 100);
    CHECK(SelectRowCandidate(low, decoded, extra).resolvedRow ==
          low.resolvedRow);
    CHECK(SelectRowCandidate({}, decoded, extra).resolvedRow ==
          decoded.resolvedRow);
    CHECK(SelectRowCandidate({}, {}, extra).resolvedRow == extra.resolvedRow);
    CHECK(!EvaluateRowColumns(false, 0x10000000ULL, true, true, 3, 100)
               .valid);
    CHECK(!EvaluateRowColumns(true, 0x10000000ULL, false, true, 3, 100)
               .valid);
    CHECK(!EvaluateRowColumns(true, 0x10000000ULL, true, true, 0, 100)
               .valid);
    return true;
}

}  // namespace

int main() {
    CHECK(TestItemIdentity());
    CHECK(TestRowMetadata());
    CHECK(TestProtectedPointerCandidate());
    CHECK(TestRowCandidateSelection());
    if (g_failures != 0) {
        std::cerr << "PickupBatchTests: " << g_failures << " failures\n";
        return 1;
    }
    return 0;
}
