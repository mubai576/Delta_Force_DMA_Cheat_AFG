#include "../Memory/AtkThreadXStateWire.h"

#include <array>
#include <cstddef>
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

bool TestAbiLayout() {
    using namespace atk_xstate;
    CHECK(sizeof(WireConnectOptions) == 24u);
    CHECK(sizeof(WireQuicConnectOptions) == 56u);
    CHECK(sizeof(WireResult) == 24u);
    CHECK(sizeof(WireQuery) == 40u);
    CHECK(sizeof(WirePageInfo) == 24u);
    CHECK(sizeof(WireThreadEntry) == 760u);
    CHECK(offsetof(WireThreadEntry, thread_id) == 0u);
    CHECK(offsetof(WireThreadEntry, status) == 12u);
    CHECK(offsetof(WireThreadEntry, ymm_hi) == 504u);
    CHECK(kMaxThreadsPerPage == 32u);
    CHECK(kMaskYmm == 4u);
    CHECK(kPermHook == 4u);
    CHECK(kFlagRunningOnly == 1u);
    CHECK(kFlagProbeCache == 2u);
    CHECK(kKnownFlags == 3u);
    CHECK(kSourceEptProbe == 3u);
    CHECK(kRespFlagMore == 1u);
    CHECK(kRespFlagTruncated == 2u);
    return true;
}

bool TestQueryFields() {
    using namespace atk_xstate;
    WireQuery query{};
    query.struct_size = sizeof(query);
    query.process_id = 19408u;
    query.thread_id = 0u;
    query.register_mask = kMaskYmm;
    query.max_threads = ClampPageThreads(99u);
    query.flags = kFlagRunningOnly;
    query.cursor = 0u;
    query.thread_id_count = 0u;
    query.thread_ids = nullptr;

    CHECK(query.struct_size == 40u);
    CHECK(query.process_id == 19408u);
    CHECK(query.max_threads == kMaxThreadsPerPage);
    CHECK(ClampPageThreads(0u) == kMaxThreadsPerPage);
    CHECK(ClampPageThreads(7u) == 7u);

    std::uint32_t tids[2] = {123u, 456u};
    query.flags = 0u;
    query.thread_id_count = 2u;
    query.thread_ids = tids;
    CHECK(query.thread_ids[1] == 456u);
    return true;
}

bool TestPagination() {
    using namespace atk_xstate;
    WirePageInfo page{};
    page.struct_size = sizeof(page);
    page.thread_count = 32u;
    page.scanned_threads = 32u;
    page.next_cursor = 5540u;
    page.resp_flags = kRespFlagMore;

    std::uint32_t next = 0u;
    CHECK(NextPageCursor(page, 0u, &next));
    CHECK(next == 5540u);

    // Final page clears MORE and NextCursor.
    page.resp_flags = 0u;
    page.next_cursor = 0u;
    CHECK(!NextPageCursor(page, 5540u, &next));

    // Defensive: MORE without forward progress must stop.
    page.resp_flags = kRespFlagMore;
    page.next_cursor = 5540u;
    CHECK(!NextPageCursor(page, 5540u, &next));
    page.next_cursor = 0u;
    CHECK(!NextPageCursor(page, 5540u, &next));

    // TRUNCATED is reported independently and does not imply another page.
    page.resp_flags = kRespFlagTruncated;
    page.next_cursor = 6000u;
    CHECK(!NextPageCursor(page, 5540u, &next));
    return true;
}

bool TestCandidateFiltering() {
    using namespace atk_xstate;
    WireThreadEntry entry{};
    entry.thread_id = 0x1234u;
    entry.source = kSourceKernelSave;
    entry.valid_mask = kMaskYmm;
    entry.status = 0;
    for (std::size_t i = 0u; i < 16u; ++i) {
        entry.ymm_hi[15][i] = static_cast<std::uint8_t>(0xA0u + i);
    }

    std::vector<Candidate> candidates;
    CHECK(AppendYmmCandidate(entry, &candidates));
    CHECK(candidates.size() == 1u);
    CHECK(candidates[0].thread_id == 0x1234u);
    CHECK(candidates[0].source == kSourceKernelSave);
    CHECK(candidates[0].valid_mask == kMaskYmm);
    CHECK(candidates[0].ymm15_hi[0] == 0xA0u);
    CHECK(candidates[0].ymm15_hi[15] == 0xAFu);

    // Duplicate YMM15_hi from another thread is de-duplicated.
    entry.thread_id = 0x5678u;
    entry.source = kSourceVmxRoot;
    CHECK(!AppendYmmCandidate(entry, &candidates));
    CHECK(candidates.size() == 1u);

    // Different non-zero YMM15_hi is appended.
    entry.thread_id = 0x9ABCu;
    entry.ymm_hi[15][0] = 0x11u;
    CHECK(AppendYmmCandidate(entry, &candidates));
    CHECK(candidates.size() == 2u);
    CHECK(candidates[1].thread_id == 0x9ABCu);
    CHECK(candidates[1].source == kSourceVmxRoot);

    // Zero YMM15_hi is ignored even if ValidMask claims YMM.
    WireThreadEntry zero{};
    zero.thread_id = 0x7777u;
    zero.valid_mask = kMaskYmm;
    CHECK(!AppendYmmCandidate(zero, &candidates));
    CHECK(candidates.size() == 2u);

    // Entries without YMM valid bit are ignored.
    entry.thread_id = 0x8888u;
    entry.valid_mask = kMaskGpr;
    entry.ymm_hi[15][0] = 0x22u;
    CHECK(!AppendYmmCandidate(entry, &candidates));
    CHECK(candidates.size() == 2u);

    // Invalid inputs are rejected.
    CHECK(!AppendYmmCandidate(entry, nullptr));
    return true;
}

}  // namespace

int main() {
    CHECK(TestAbiLayout());
    CHECK(TestQueryFields());
    CHECK(TestPagination());
    CHECK(TestCandidateFiltering());
    if (g_failures != 0) {
        std::cerr << "AtkThreadXStateTests: " << g_failures << " failures\n";
        return 1;
    }
    std::cout << "AtkThreadXStateTests: all checks passed\n";
    return 0;
}
