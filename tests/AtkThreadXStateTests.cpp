#include "../Memory/AtkThreadXStateWire.h"
#include "../Read/PositionCaptureFormat.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <limits>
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

bool TestCaptureAbi() {
    using namespace atk_xstate;
    CHECK(sizeof(WireCaptureSlotDesc) == 32u);
    CHECK(sizeof(WireCaptureInstallParams) == 360u);
    CHECK(offsetof(WireCaptureInstallParams, exit_addresses) == 0x28u);
    CHECK(offsetof(WireCaptureInstallParams, slots) == 0x68u);
    CHECK(offsetof(WireCaptureInstallParams, module_name) == 0xe8u);
    CHECK(sizeof(WireCapturePollParams) == 40u);
    CHECK(offsetof(WireCapturePollParams, after_seq) == 0x08u);
    CHECK(sizeof(WireCapturePollInfo) == 40u);
    CHECK(offsetof(WireCapturePollInfo, last_seq) == 0x10u);
    CHECK(sizeof(WireCaptureSlotResult) == 24u);
    CHECK(sizeof(WireCaptureEvent) == 320u);
    CHECK(offsetof(WireCaptureEvent, entry_gpr) == 0x38u);
    CHECK(offsetof(WireCaptureEvent, exit_xmm0) == 0xc8u);
    CHECK(offsetof(WireCaptureEvent, slot_count) == 0xd8u);
    CHECK(offsetof(WireCaptureEvent, slots) == 0xe0u);
    CHECK(kCapMaxSlots == 4u);
    CHECK(kCapMaxExitAddrs == 8u);
    CHECK(kCapMaxEventsPerPoll == 64u);
    CHECK(kCapMaxPollBytes == 65536u);
    CHECK(kCapModeProbeSingle == 1u);
    CHECK(kCapModeProbePair == 2u);
    CHECK(kCapScopeUser == 1u);
    CHECK(kCapRegRdx == 3u);
    CHECK(kCapEvtFlagPaired == 0x10u);
    CHECK(kCapEvtFlagHasEntryRegs == 0x01u);
    CHECK(kCapEvtFlagHasExitXmm0 == 0x04u);
    CHECK(kCapPollFlagPeek == 0x01u);
    return true;
}

bool TestCaptureRecordParsing() {
    using namespace atk_xstate;
    // Header-only record (SlotCount=0) of 320 bytes followed by a second
    // record with one valid 8-byte slot payload at offset 320.
    std::vector<std::uint8_t> payload(320u + 328u, 0u);
    WireCaptureEvent first{};
    first.record_bytes = 320u;
    first.event_seq = 7u;
    std::memcpy(payload.data(), &first, sizeof(first));

    WireCaptureEvent second{};
    second.record_bytes = 328u;
    second.event_seq = 8u;
    second.slot_count = 1u;
    second.slots[0].bytes_captured = 8u;
    second.slots[0].data_offset = 320u;
    second.slots[0].resolved_va = 0x12345678u;
    std::memcpy(payload.data() + 320u, &second, sizeof(second));

    std::size_t cursor = 0u;
    WireCaptureEvent parsed{};
    CHECK(ParseCaptureEventRecord(payload.data(), payload.size(), &cursor,
                                  &parsed));
    CHECK(parsed.record_bytes == 320u);
    CHECK(parsed.event_seq == 7u);
    CHECK(cursor == 320u);
    CHECK(ParseCaptureEventRecord(payload.data(), payload.size(), &cursor,
                                  &parsed));
    CHECK(parsed.record_bytes == 328u);
    CHECK(parsed.event_seq == 8u);
    CHECK(parsed.slot_count == 1u);
    CHECK(parsed.slots[0].bytes_captured == 8u);
    CHECK(parsed.slots[0].data_offset == 320u);
    CHECK(cursor == payload.size());
    // No further complete record.
    CHECK(!ParseCaptureEventRecord(payload.data(), payload.size(), &cursor,
                                   &parsed));

    // Malformed/truncated records are rejected.
    cursor = 0u;
    std::vector<std::uint8_t> truncated(payload.begin(), payload.begin() + 100);
    CHECK(!ParseCaptureEventRecord(truncated.data(), truncated.size(), &cursor,
                                   &parsed));
    WireCaptureEvent bad_size{};
    bad_size.record_bytes = 300u;
    std::vector<std::uint8_t> malformed(320u, 0u);
    std::memcpy(malformed.data(), &bad_size, sizeof(bad_size));
    cursor = 0u;
    CHECK(!ParseCaptureEventRecord(malformed.data(), malformed.size(), &cursor,
                                   &parsed));
    // Slot payload out of record bounds is rejected.
    WireCaptureEvent bad_slot{};
    bad_slot.record_bytes = 320u;
    bad_slot.slot_count = 1u;
    bad_slot.slots[0].bytes_captured = 4u;
    bad_slot.slots[0].data_offset = 320u;
    std::memcpy(malformed.data(), &bad_slot, sizeof(bad_slot));
    cursor = 0u;
    CHECK(!ParseCaptureEventRecord(malformed.data(), malformed.size(), &cursor,
                                   &parsed));
    // MoreAvailable and full-page hints.
    WireCapturePollInfo info{};
    CHECK(!CapturePollHasMore(info));
    info.event_count = 64u;
    CHECK(CapturePollHasMore(info));
    info.event_count = 0u;
    info.more_available = 1u;
    CHECK(CapturePollHasMore(info));
    return true;
}

bool TestDispatcherDecode() {
    using namespace position_capture;
    using namespace atk_xstate;
    WireCaptureEvent evt{};
    evt.capture_id = 42u;
    evt.process_id = 1234u;
    evt.target_address = 0x143187F60ULL;
    evt.flags = kCapEvtFlagPaired | kCapEvtFlagHasEntryRegs |
                kCapEvtFlagHasExitXmm0;
    const std::uint64_t component = 0x1A2B3C40ULL;
    evt.entry_gpr[kCapRegRdx - 1u] = component + kComponentHandlerOffset;
    const float x = 1234.5f, y = -678.25f, z = 42.0f;
    std::memcpy(evt.exit_xmm0 + 0, &x, 4);
    std::memcpy(evt.exit_xmm0 + 4, &y, 4);
    std::memcpy(evt.exit_xmm0 + 8, &z, 4);

    DispatcherSample sample{};
    CHECK(DecodeDispatcherPair(evt, evt.target_address, evt.capture_id,
                               evt.process_id, &sample));
    CHECK(sample.component == component);
    CHECK(sample.x == x && sample.y == y && sample.z == z);

    // Missing paired/entry/xmm flags are rejected.
    WireCaptureEvent bad = evt;
    bad.flags &= ~kCapEvtFlagPaired;
    CHECK(!DecodeDispatcherPair(bad, evt.target_address, evt.capture_id,
                                evt.process_id, &sample));
    bad = evt;
    bad.flags &= ~kCapEvtFlagHasExitXmm0;
    CHECK(!DecodeDispatcherPair(bad, evt.target_address, evt.capture_id,
                                evt.process_id, &sample));
    // Wrong capture id / pid / target rejected.
    CHECK(!DecodeDispatcherPair(evt, evt.target_address, 41u, evt.process_id,
                                &sample));
    CHECK(!DecodeDispatcherPair(evt, evt.target_address, evt.capture_id,
                                999u, &sample));
    CHECK(!DecodeDispatcherPair(evt, evt.target_address + 1u, evt.capture_id,
                                evt.process_id, &sample));
    // Bad RDX/component alignment rejected.
    bad = evt;
    bad.entry_gpr[kCapRegRdx - 1u] = kComponentHandlerOffset;
    CHECK(!DecodeDispatcherPair(bad, evt.target_address, evt.capture_id,
                                evt.process_id, &sample));
    bad = evt;
    bad.entry_gpr[kCapRegRdx - 1u] = component + 1u + kComponentHandlerOffset;
    CHECK(!DecodeDispatcherPair(bad, evt.target_address, evt.capture_id,
                                evt.process_id, &sample));
    // Non-finite / out-of-bounds / all-zero positions are rejected.
    bad = evt;
    const float nan = std::numeric_limits<float>::quiet_NaN();
    std::memcpy(bad.exit_xmm0 + 0, &nan, 4);
    CHECK(!DecodeDispatcherPair(bad, evt.target_address, evt.capture_id,
                                evt.process_id, &sample));
    bad = evt;
    const float huge = 2.0e6f;
    std::memcpy(bad.exit_xmm0 + 4, &huge, 4);
    CHECK(!DecodeDispatcherPair(bad, evt.target_address, evt.capture_id,
                                evt.process_id, &sample));
    bad = evt;
    const float zero = 0.f, zeroZ = 0.5f;
    std::memcpy(bad.exit_xmm0 + 0, &zero, 4);
    std::memcpy(bad.exit_xmm0 + 4, &zero, 4);
    std::memcpy(bad.exit_xmm0 + 8, &zeroZ, 4);
    CHECK(!DecodeDispatcherPair(bad, evt.target_address, evt.capture_id,
                                evt.process_id, &sample));
    // Z-only position is kept for mesh decoding.
    CHECK(ValidCapturedPosition(0.f, 0.f, 50.f));
    CHECK(!ValidCapturedPosition(0.f, 0.f, 0.f));

    // Detailed failure reasons keep aggregated rejection diagnostics
    // actionable (flags vs RDX vs pointer alignment vs position sanity).
    DecodeFailure failure = DecodeFailure::None;
    bad = evt;
    bad.flags &= ~kCapEvtFlagPaired;
    CHECK(!DecodeDispatcherPairEx(bad, evt.target_address, evt.capture_id,
                                  evt.process_id, &sample, &failure));
    CHECK(failure == DecodeFailure::Flags);
    bad = evt;
    bad.entry_gpr[kCapRegRdx - 1u] = kComponentHandlerOffset;
    CHECK(!DecodeDispatcherPairEx(bad, evt.target_address, evt.capture_id,
                                  evt.process_id, &sample, &failure));
    CHECK(failure == DecodeFailure::Rdx);
    bad = evt;
    bad.entry_gpr[kCapRegRdx - 1u] = component + 4u + kComponentHandlerOffset;
    CHECK(!DecodeDispatcherPairEx(bad, evt.target_address, evt.capture_id,
                                  evt.process_id, &sample, &failure));
    CHECK(failure == DecodeFailure::Component);
    bad = evt;
    std::memcpy(bad.exit_xmm0 + 0, &nan, 4);
    CHECK(!DecodeDispatcherPairEx(bad, evt.target_address, evt.capture_id,
                                  evt.process_id, &sample, &failure));
    CHECK(failure == DecodeFailure::PositionBad);
    bad = evt;
    std::memcpy(bad.exit_xmm0 + 0, &zero, 4);
    std::memcpy(bad.exit_xmm0 + 4, &zero, 4);
    std::memcpy(bad.exit_xmm0 + 8, &zeroZ, 4);
    CHECK(!DecodeDispatcherPairEx(bad, evt.target_address, evt.capture_id,
                                  evt.process_id, &sample, &failure));
    CHECK(failure == DecodeFailure::PositionZero);
    return true;
}

bool TestCaptureActivationPolicy() {
    using namespace position_capture;
    CHECK(!CaptureEnabledFromEnvValue(nullptr));
    CHECK(!CaptureEnabledFromEnvValue(""));
    CHECK(!CaptureEnabledFromEnvValue("0"));
    CHECK(CaptureEnabledFromEnvValue("1"));
    CHECK(!CaptureEnabledFromEnvValue("true"));
    CHECK(!CaptureEnabledFromEnvValue("01"));
    CHECK(!CaptureEnabledFromEnvValue(" 1"));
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
    CHECK(TestCaptureAbi());
    CHECK(TestCaptureRecordParsing());
    CHECK(TestDispatcherDecode());
    CHECK(TestCaptureActivationPolicy());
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
