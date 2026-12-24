#include "../Memory/Atkf1ChainWire.h"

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
    using namespace atkf1_chain;
    std::array<std::uint8_t, 8> outA{};
    std::array<std::uint8_t, 4> outB{};

    Item items[2]{};
    items[0].baseAddress = 0x400000ULL;
    items[0].flags = kFlagVirtual;
    items[0].hopCount = 2;
    items[0].offsets[0] = 0x10;
    items[0].offsets[1] = -0x08;
    items[0].finalOffset = 0x20;
    items[0].finalLength = static_cast<std::uint32_t>(outA.size());
    items[0].outputBuffer = outA.data();

    items[1].dtb = 0x20000ULL;
    items[1].baseAddress = 0x31040ULL;
    items[1].flags = kFlagPhysical | kFlagPtr32;
    items[1].hopCount = 1;
    items[1].offsets[0] = -0x10;
    items[1].finalOffset = 0x08;
    items[1].finalLength = static_cast<std::uint32_t>(outB.size());
    items[1].outputBuffer = outB.data();

    std::vector<std::uint8_t> request;
    CHECK(BuildRequest(items, 2, 0x10000ULL, &request));
    CHECK(request.size() == sizeof(WireRequestHeader) + 2 * sizeof(WireItem));

    WireRequestHeader header{};
    std::memcpy(&header, request.data(), sizeof(header));
    CHECK(header.itemCount == 2);
    CHECK(header.totalFinalBytes == 12);

    WireItem wire[2]{};
    std::memcpy(wire, request.data() + sizeof(WireRequestHeader), sizeof(wire));
    CHECK(wire[0].dtb == 0x10000ULL);
    CHECK(wire[0].baseAddress == 0x400000ULL);
    CHECK(wire[0].finalOffset == 0x20);
    CHECK(wire[0].flags == kFlagVirtual);
    CHECK(wire[0].hopCount == 2);
    CHECK(wire[0].finalLength == 8);
    CHECK(wire[0].reserved == 0);
    CHECK(wire[0].offsets[0] == 0x10);
    CHECK(wire[0].offsets[1] == -0x08);
    CHECK(wire[0].offsets[2] == 0);

    CHECK(wire[1].dtb == 0x20000ULL);
    CHECK(wire[1].baseAddress == 0x31040ULL);
    CHECK(wire[1].flags == (kFlagPhysical | kFlagPtr32));
    CHECK(wire[1].hopCount == 1);
    CHECK(wire[1].offsets[0] == -0x10);
    CHECK(wire[1].offsets[1] == 0);

    CHECK(!BuildRequest(items, 2, 0ULL, &request));  // virtual item has no DTB

    items[0].dtb = 0x10000ULL;  // explicit virtual DTB works even with no default
    items[1].flags = kFlagPhysical;  // physical chain does not need a DTB
    CHECK(BuildRequest(items, 2, 0ULL, &request));

    items[0].flags |= (1u << 20);
    CHECK(!BuildRequest(items, 2, 0x10000ULL, &request));
    items[0].flags = kFlagVirtual;
    items[0].hopCount = kMaxHops + 1u;
    CHECK(!BuildRequest(items, 2, 0x10000ULL, &request));
    items[0].hopCount = 1;
    items[0].finalLength = 0;
    CHECK(!BuildRequest(items, 2, 0x10000ULL, &request));
    items[0].finalLength = kMaxFinalBytes + 1u;
    CHECK(!BuildRequest(items, 2, 0x10000ULL, &request));
    items[0].finalLength = 8;
    items[0].outputBuffer = nullptr;
    CHECK(!BuildRequest(items, 2, 0x10000ULL, &request));
    CHECK(!BuildRequest(items, 0, 0x10000ULL, &request));
    CHECK(!BuildRequest(nullptr, 1, 0x10000ULL, &request));
    return true;
}

bool TestResponseParsing() {
    using namespace atkf1_chain;
    std::array<std::uint8_t, 8> out0{};
    std::array<std::uint8_t, 8> out1{};
    out1.fill(0xEE);
    std::array<std::uint8_t, 4> out2{};
    Item items[3]{};
    items[0].finalLength = 8;
    items[0].outputBuffer = out0.data();
    items[1].finalLength = 8;
    items[1].outputBuffer = out1.data();
    items[2].finalLength = 4;
    items[2].outputBuffer = out2.data();
    Result results[3]{};

    const std::size_t headerBytes = sizeof(WireResponseHeader);
    const std::size_t resultsBytes = 3 * sizeof(WireResult);
    const std::size_t dataOffset = headerBytes + resultsBytes;
    std::vector<std::uint8_t> response(dataOffset + 12, 0u);
    WireResponseHeader header{};
    header.itemCount = 3;
    header.dataSectionOffset = static_cast<std::uint32_t>(dataOffset);
    header.dataSectionLength = 12;
    std::memcpy(response.data(), &header, headerBytes);

    WireResult wire[3]{};
    wire[0].status = kStatusOk;
    wire[0].bytesRead = 8;
    wire[0].dataOffset = 0;
    wire[0].resolvedAddress = 0x402110ULL;
    wire[1].status = kStatusNullPointer;
    wire[1].failedHop = 1;
    wire[1].bytesRead = 0;
    wire[2].status = kStatusOk;
    wire[2].bytesRead = 4;
    wire[2].dataOffset = 8;
    wire[2].resolvedAddress = 0x500000ULL;
    std::memcpy(response.data() + headerBytes, wire, sizeof(wire));
    std::memcpy(response.data() + dataOffset, "ABCDEFGH", 8);
    std::memcpy(response.data() + dataOffset + 8, "WXYZ", 4);

    CHECK(ParseResponse(response.data(), response.size(), items, 3, results));
    CHECK(results[0].status == kStatusOk);
    CHECK(results[0].bytesRead == 8);
    CHECK(results[0].resolvedAddress == 0x402110ULL);
    CHECK(std::memcmp(out0.data(), "ABCDEFGH", 8) == 0);
    CHECK(results[1].status == kStatusNullPointer);
    CHECK(results[1].failedHop == 1);
    CHECK(results[1].bytesRead == 0);
    CHECK(out1[0] == 0xEE);
    CHECK(results[2].status == kStatusOk);
    CHECK(std::memcmp(out2.data(), "WXYZ", 4) == 0);

    // Wrong item count.
    header.itemCount = 2;
    std::memcpy(response.data(), &header, headerBytes);
    CHECK(!ParseResponse(response.data(), response.size(), items, 3, results));
    header.itemCount = 3;
    std::memcpy(response.data(), &header, headerBytes);

    // Data section starts inside the result table.
    header.dataSectionOffset = static_cast<std::uint32_t>(dataOffset - 1);
    std::memcpy(response.data(), &header, headerBytes);
    CHECK(!ParseResponse(response.data(), response.size(), items, 3, results));
    header.dataSectionOffset = static_cast<std::uint32_t>(dataOffset);
    std::memcpy(response.data(), &header, headerBytes);

    // Data section longer than the total final bytes.
    header.dataSectionLength = 13;
    std::memcpy(response.data(), &header, headerBytes);
    CHECK(!ParseResponse(response.data(), response.size(), items, 3, results));
    header.dataSectionLength = 12;
    std::memcpy(response.data(), &header, headerBytes);

    // Truncated response.
    CHECK(!ParseResponse(response.data(), response.size() - 1, items, 3, results));

    // OK item reports partial bytes.
    wire[0].bytesRead = 4;
    std::memcpy(response.data() + headerBytes, wire, sizeof(wire));
    CHECK(!ParseResponse(response.data(), response.size(), items, 3, results));
    wire[0].bytesRead = 8;

    // Failed item must not carry data.
    wire[1].bytesRead = 4;
    std::memcpy(response.data() + headerBytes, wire, sizeof(wire));
    CHECK(!ParseResponse(response.data(), response.size(), items, 3, results));
    wire[1].bytesRead = 0;

    // Data offset outside the data section.
    wire[2].dataOffset = 10;
    std::memcpy(response.data() + headerBytes, wire, sizeof(wire));
    CHECK(!ParseResponse(response.data(), response.size(), items, 3, results));
    wire[2].dataOffset = 8;
    std::memcpy(response.data() + headerBytes, wire, sizeof(wire));

    // Unknown status.
    wire[1].status = 99;
    std::memcpy(response.data() + headerBytes, wire, sizeof(wire));
    CHECK(!ParseResponse(response.data(), response.size(), items, 3, results));
    wire[1].status = kStatusNullPointer;
    std::memcpy(response.data() + headerBytes, wire, sizeof(wire));

    // Invalid item definition.
    items[0].outputBuffer = nullptr;
    CHECK(!ParseResponse(response.data(), response.size(), items, 3, results));
    return true;
}

}  // namespace

int main() {
    CHECK(TestRequestLayout());
    CHECK(TestResponseParsing());
    if (g_failures != 0) {
        std::cerr << "Atkf1ChainTests: " << g_failures << " failures\n";
        return 1;
    }
    std::cout << "Atkf1ChainTests: all checks passed\n";
    return 0;
}
