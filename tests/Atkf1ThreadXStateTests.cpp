#include "../Memory/Atkf1ThreadXStateWire.h"

#include <array>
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

bool TestRequestLayout() {
    using namespace atkf1_xstate;
    std::vector<std::uint8_t> request;
    CHECK(BuildRequest(17344u, 0x7B8CULL, kMaxCandidates, &request));
    CHECK(request.size() == sizeof(WireRequest));
    WireRequest wire{};
    std::memcpy(&wire, request.data(), sizeof(wire));
    CHECK(wire.process_id == 17344u);
    CHECK(wire.max_candidates == kMaxCandidates);
    CHECK(wire.thread_handle == 0x7B8CULL);
    CHECK(wire.flags == kFlagAnchor);
    CHECK(wire.reserved == 0u);

    // Zero anchor handle asks the agent to enumerate all target threads.
    CHECK(BuildRequest(42u, 0ULL, 0u, &request));
    std::memcpy(&wire, request.data(), sizeof(wire));
    CHECK(wire.process_id == 42u);
    CHECK(wire.max_candidates == 1u);
    CHECK(wire.thread_handle == 0ULL);
    CHECK(wire.flags == 0u);

    CHECK(BuildRequest(42u, 1ULL, 999u, &request));
    std::memcpy(&wire, request.data(), sizeof(wire));
    CHECK(wire.max_candidates == kMaxCandidates);

    CHECK(!BuildRequest(0u, 0x7B8CULL, kMaxCandidates, &request));
    CHECK(!BuildRequest(42u, 0x800000000000ULL, kMaxCandidates, &request));
    CHECK(!BuildRequest(42u, 0x7B8CULL, kMaxCandidates, nullptr));
    return true;
}

bool TestResponseParsing() {
    using namespace atkf1_xstate;
    const std::size_t headerBytes = sizeof(WireResponseHeader);
    std::vector<std::uint8_t> response(
        headerBytes + 2u * sizeof(WireCandidate), 0u);
    WireResponseHeader header{};
    header.candidate_count = 2u;
    header.win32_error = 5;
    std::memcpy(response.data(), &header, sizeof(header));

    WireCandidate wire[2]{};
    wire[0].thread_id = 0x1234u;
    wire[0].flags = kFlagAnchor;
    for (std::size_t i = 0u; i < 16u; ++i) {
        wire[0].ymm15_hi[i] = static_cast<std::uint8_t>(0xA0u + i);
        wire[1].ymm15_hi[i] = static_cast<std::uint8_t>(0x30u + i);
    }
    wire[1].thread_id = 0x5678u;
    std::memcpy(response.data() + headerBytes, wire, sizeof(wire));

    std::vector<Candidate> candidates;
    std::int32_t win32Error = 0;
    CHECK(ParseResponse(response.data(), response.size(), kMaxCandidates,
                        &candidates, &win32Error));
    CHECK(win32Error == 5);
    CHECK(candidates.size() == 2u);
    CHECK(candidates[0].thread_id == 0x1234u);
    CHECK(candidates[0].flags == kFlagAnchor);
    CHECK(candidates[0].ymm15_hi[0] == 0xA0u);
    CHECK(candidates[0].ymm15_hi[15] == 0xAFu);
    CHECK(candidates[1].thread_id == 0x5678u);
    CHECK(candidates[1].flags == 0u);
    CHECK(candidates[1].ymm15_hi[15] == 0x3Fu);

    // Zero candidates with an error code is a valid response (e.g. access denied).
    std::vector<std::uint8_t> emptyResponse(headerBytes, 0u);
    header.candidate_count = 0u;
    header.win32_error = 87;
    std::memcpy(emptyResponse.data(), &header, sizeof(header));
    CHECK(ParseResponse(emptyResponse.data(), emptyResponse.size(),
                        kMaxCandidates, &candidates, &win32Error));
    CHECK(candidates.empty());
    CHECK(win32Error == 87);

    // Truncated / oversized payloads.
    CHECK(!ParseResponse(response.data(), response.size() - 1u, kMaxCandidates,
                         &candidates, &win32Error));
    std::vector<std::uint8_t> extra = response;
    extra.push_back(0u);
    CHECK(!ParseResponse(extra.data(), extra.size(), kMaxCandidates,
                         &candidates, &win32Error));
    CHECK(!ParseResponse(response.data(), sizeof(WireResponseHeader) - 1u,
                         kMaxCandidates, &candidates, &win32Error));
    CHECK(!ParseResponse(nullptr, response.size(), kMaxCandidates,
                         &candidates, &win32Error));
    CHECK(!ParseResponse(response.data(), response.size(), kMaxCandidates,
                         nullptr, &win32Error));

    // Candidate count exceeds parser limit or caller limit.
    header.candidate_count = kMaxCandidates + 1u;
    std::memcpy(response.data(), &header, sizeof(header));
    CHECK(!ParseResponse(response.data(), response.size(), kMaxCandidates,
                         &candidates, &win32Error));
    header.candidate_count = 2u;
    std::memcpy(response.data(), &header, sizeof(header));
    CHECK(!ParseResponse(response.data(), response.size(), 1u, &candidates,
                         &win32Error));

    // Restore valid header and tamper reserved/flags fields.
    std::memcpy(response.data(), &header, sizeof(header));
    header.reserved = 1u;
    std::memcpy(response.data(), &header, sizeof(header));
    CHECK(!ParseResponse(response.data(), response.size(), kMaxCandidates,
                         &candidates, &win32Error));
    header.reserved = 0u;
    header.reserved2 = 1u;
    std::memcpy(response.data(), &header, sizeof(header));
    CHECK(!ParseResponse(response.data(), response.size(), kMaxCandidates,
                         &candidates, &win32Error));
    header.reserved2 = 0u;
    std::memcpy(response.data(), &header, sizeof(header));

    wire[1].reserved = 1u;
    std::memcpy(response.data() + headerBytes, wire, sizeof(wire));
    CHECK(!ParseResponse(response.data(), response.size(), kMaxCandidates,
                         &candidates, &win32Error));
    wire[1].reserved = 0u;
    wire[1].flags = kFlagDriver;
    std::memcpy(response.data() + headerBytes, wire, sizeof(wire));
    CHECK(ParseResponse(response.data(), response.size(), kMaxCandidates,
                        &candidates, &win32Error));
    CHECK(candidates.size() == 2u && candidates[1].flags == kFlagDriver);
    wire[1].flags = 1u << 20;
    std::memcpy(response.data() + headerBytes, wire, sizeof(wire));
    CHECK(!ParseResponse(response.data(), response.size(), kMaxCandidates,
                         &candidates, &win32Error));
    wire[1].flags = 0u;
    std::memcpy(response.data() + headerBytes, wire, sizeof(wire));

    // Verify a failure leaves no stale candidates.
    CHECK(ParseResponse(response.data(), response.size(), kMaxCandidates,
                        &candidates, &win32Error));
    header.reserved = 1u;
    std::memcpy(response.data(), &header, sizeof(header));
    CHECK(!ParseResponse(response.data(), response.size(), kMaxCandidates,
                         &candidates, &win32Error));
    return true;
}

}  // namespace

int main() {
    CHECK(TestRequestLayout());
    CHECK(TestResponseParsing());
    if (g_failures != 0) {
        std::cerr << "Atkf1ThreadXStateTests: " << g_failures << " failures\n";
        return 1;
    }
    std::cout << "Atkf1ThreadXStateTests: all checks passed\n";
    return 0;
}
