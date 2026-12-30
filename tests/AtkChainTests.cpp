#include "../Memory/AtkChainWire.h"
#include "../Update/BoneBatch.h"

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
    using namespace atk_chain;
    std::array<std::uint8_t, 8> outA{};
    std::array<std::uint8_t, 4> outB{};
    std::array<std::uint8_t, 16> outChild{};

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
    CHECK(wire[0].parentIndex == 0);
    CHECK(wire[0].offsets[0] == 0x10);
    CHECK(wire[0].offsets[1] == -0x08);
    CHECK(wire[0].offsets[2] == 0);

    CHECK(wire[1].dtb == 0x20000ULL);
    CHECK(wire[1].baseAddress == 0x31040ULL);
    CHECK(wire[1].flags == (kFlagPhysical | kFlagPtr32));
    CHECK(wire[1].hopCount == 1);
    CHECK(wire[1].parentIndex == 0);
    CHECK(wire[1].offsets[0] == -0x10);
    CHECK(wire[1].offsets[1] == 0);

    // Parent/child fan-out: a zero-length parent resolves the shared prefix
    // address; the child inherits its DTB when its own dtb is 0.
    Item family[2]{};
    family[0].baseAddress = 0x500000ULL;
    family[0].flags = kFlagVirtual;
    family[0].hopCount = 1;
    family[0].offsets[0] = 0x28;
    family[0].finalLength = 0;  // address resolution only
    family[0].outputBuffer = nullptr;

    family[1].dtb = 0;
    family[1].flags = kFlagVirtual | kFlagHasParent;
    family[1].parentIndex = 0;
    family[1].hopCount = 0;
    family[1].finalOffset = 0x10;
    family[1].finalLength = static_cast<std::uint32_t>(outChild.size());
    family[1].outputBuffer = outChild.data();

    CHECK(BuildRequest(family, 2, 0x10000ULL, &request));
    CHECK(request.size() == sizeof(WireRequestHeader) + 2 * sizeof(WireItem));
    std::memcpy(&header, request.data(), sizeof(header));
    CHECK(header.itemCount == 2 && header.totalFinalBytes == 16);
    std::memcpy(wire, request.data() + sizeof(WireRequestHeader), sizeof(wire));
    CHECK(wire[0].dtb == 0x10000ULL);
    CHECK(wire[0].flags == kFlagVirtual);
    CHECK(wire[0].parentIndex == 0);
    CHECK(wire[0].finalLength == 0);
    CHECK(wire[1].dtb == 0);  // inherited from parent by the driver
    CHECK(wire[1].flags == (kFlagVirtual | kFlagHasParent));
    CHECK(wire[1].parentIndex == 0);
    CHECK(wire[1].finalOffset == 0x10);
    CHECK(wire[1].finalLength == 16);

    // A zero-length physical resolver needs no DTB and no output buffer.
    Item resolvePhysical{};
    resolvePhysical.flags = kFlagPhysical;
    resolvePhysical.hopCount = 1;
    resolvePhysical.offsets[0] = 0x40;
    CHECK(BuildRequest(&resolvePhysical, 1, 0ULL, &request));
    std::memcpy(&header, request.data(), sizeof(header));
    CHECK(header.totalFinalBytes == 0);

    // Bad parent references / flags.
    family[1].parentIndex = 1;  // points at itself, not an earlier item
    CHECK(!BuildRequest(family, 2, 0x10000ULL, &request));
    family[1].parentIndex = -1;
    CHECK(!BuildRequest(family, 2, 0x10000ULL, &request));
    family[1].parentIndex = 2;
    CHECK(!BuildRequest(family, 2, 0x10000ULL, &request));
    family[1].parentIndex = 0;
    family[0].parentIndex = 1;  // root must leave parentIndex == 0
    CHECK(!BuildRequest(family, 2, 0x10000ULL, &request));
    family[0].parentIndex = 0;
    family[1].parentIndex = 1;
    family[1].flags = kFlagVirtual;  // parentIndex nonzero without flag
    CHECK(!BuildRequest(family, 2, 0x10000ULL, &request));
    family[1].parentIndex = 0;
    family[1].flags = kFlagVirtual | kFlagHasParent;

    // Root virtual item without a DTB still fails; a child may inherit.
    CHECK(!BuildRequest(items, 2, 0ULL, &request));

    items[0].dtb = 0x10000ULL;  // explicit virtual DTB works even with no default
    items[1].flags = kFlagPhysical;  // physical chain does not need a DTB
    CHECK(BuildRequest(items, 2, 0ULL, &request));

    items[0].flags |= (1u << 20);
    CHECK(!BuildRequest(items, 2, 0x10000ULL, &request));
    items[1].flags = kFlagVirtual | kFlagHasParent;
    items[0].flags = kFlagVirtual;
    items[0].hopCount = kMaxHops + 1u;
    CHECK(!BuildRequest(items, 2, 0x10000ULL, &request));
    items[0].hopCount = 1;
    items[0].finalLength = kMaxFinalBytes + 1u;
    CHECK(!BuildRequest(items, 2, 0x10000ULL, &request));
    items[0].finalLength = 8;
    items[0].outputBuffer = nullptr;
    CHECK(!BuildRequest(items, 2, 0x10000ULL, &request));
    items[0].outputBuffer = outA.data();
    CHECK(!BuildRequest(items, 0, 0x10000ULL, &request));
    CHECK(!BuildRequest(nullptr, 1, 0x10000ULL, &request));
    return true;
}

bool TestResponseParsing() {
    using namespace atk_chain;
    std::array<std::uint8_t, 8> out0{};
    std::array<std::uint8_t, 8> out1{};
    out1.fill(0xEE);
    std::array<std::uint8_t, 4> out2{};
    std::array<std::uint8_t, 16> out3{};
    Item items[4]{};
    items[0].finalLength = 8;
    items[0].outputBuffer = out0.data();
    items[1].flags = kFlagVirtual | kFlagHasParent;  // child of item 0
    items[1].parentIndex = 0;
    items[1].finalLength = 8;
    items[1].outputBuffer = out1.data();
    items[2].finalLength = 4;
    items[2].outputBuffer = out2.data();
    items[3].flags = kFlagVirtual;  // zero-length address-resolution parent
    items[3].finalLength = 0;
    items[3].outputBuffer = nullptr;
    Result results[4]{};

    const std::size_t headerBytes = sizeof(WireResponseHeader);
    const std::size_t resultsBytes = 4 * sizeof(WireResult);
    const std::size_t dataOffset = headerBytes + resultsBytes;
    std::vector<std::uint8_t> response(dataOffset + 12, 0u);
    WireResponseHeader header{};
    header.itemCount = 4;
    header.dataSectionOffset = static_cast<std::uint32_t>(dataOffset);
    header.dataSectionLength = 12;
    std::memcpy(response.data(), &header, headerBytes);

    WireResult wire[4]{};
    wire[0].status = kStatusOk;
    wire[0].bytesRead = 8;
    wire[0].dataOffset = 0;
    wire[0].resolvedAddress = 0x402110ULL;
    wire[1].status = kStatusParentFailed;
    wire[1].failedHop = 1;
    wire[1].bytesRead = 0;
    wire[2].status = kStatusOk;
    wire[2].bytesRead = 4;
    wire[2].dataOffset = 8;
    wire[2].resolvedAddress = 0x500000ULL;
    wire[3].status = kStatusOk;
    wire[3].bytesRead = 0;
    wire[3].dataOffset = 0;
    wire[3].resolvedAddress = 0x600000ULL;
    std::memcpy(response.data() + headerBytes, wire, sizeof(wire));
    std::memcpy(response.data() + dataOffset, "ABCDEFGH", 8);
    std::memcpy(response.data() + dataOffset + 8, "WXYZ", 4);

    CHECK(ParseResponse(response.data(), response.size(), items, 4, results));
    CHECK(results[0].status == kStatusOk);
    CHECK(results[0].bytesRead == 8);
    CHECK(results[0].resolvedAddress == 0x402110ULL);
    CHECK(std::memcmp(out0.data(), "ABCDEFGH", 8) == 0);
    CHECK(results[1].status == kStatusParentFailed);
    CHECK(results[1].failedHop == 1);
    CHECK(results[1].bytesRead == 0);
    CHECK(out1[0] == 0xEE);
    CHECK(results[2].status == kStatusOk);
    CHECK(std::memcmp(out2.data(), "WXYZ", 4) == 0);
    CHECK(results[3].status == kStatusOk);
    CHECK(results[3].bytesRead == 0);
    CHECK(results[3].resolvedAddress == 0x600000ULL);

    // Wrong item count.
    header.itemCount = 3;
    std::memcpy(response.data(), &header, headerBytes);
    CHECK(!ParseResponse(response.data(), response.size(), items, 4, results));
    header.itemCount = 4;
    std::memcpy(response.data(), &header, headerBytes);

    // Data section starts inside the result table.
    header.dataSectionOffset = static_cast<std::uint32_t>(dataOffset - 1);
    std::memcpy(response.data(), &header, headerBytes);
    CHECK(!ParseResponse(response.data(), response.size(), items, 4, results));
    header.dataSectionOffset = static_cast<std::uint32_t>(dataOffset);
    std::memcpy(response.data(), &header, headerBytes);

    // Data section longer than the total final bytes.
    header.dataSectionLength = 13;
    std::memcpy(response.data(), &header, headerBytes);
    CHECK(!ParseResponse(response.data(), response.size(), items, 4, results));
    header.dataSectionLength = 12;
    std::memcpy(response.data(), &header, headerBytes);

    // Truncated response.
    CHECK(!ParseResponse(response.data(), response.size() - 1, items, 4, results));

    // OK item reports partial bytes.
    wire[0].bytesRead = 4;
    std::memcpy(response.data() + headerBytes, wire, sizeof(wire));
    CHECK(!ParseResponse(response.data(), response.size(), items, 4, results));
    wire[0].bytesRead = 8;

    // Zero-length OK item must report zero bytes read.
    wire[3].bytesRead = 1;
    std::memcpy(response.data() + headerBytes, wire, sizeof(wire));
    CHECK(!ParseResponse(response.data(), response.size(), items, 4, results));
    wire[3].bytesRead = 0;

    // Failed item must not carry data.
    wire[1].bytesRead = 4;
    std::memcpy(response.data() + headerBytes, wire, sizeof(wire));
    CHECK(!ParseResponse(response.data(), response.size(), items, 4, results));
    wire[1].bytesRead = 0;

    // Data offset outside the data section.
    wire[2].dataOffset = 10;
    std::memcpy(response.data() + headerBytes, wire, sizeof(wire));
    CHECK(!ParseResponse(response.data(), response.size(), items, 4, results));
    wire[2].dataOffset = 8;
    std::memcpy(response.data() + headerBytes, wire, sizeof(wire));

    // Unknown status.
    wire[1].status = 99;
    std::memcpy(response.data() + headerBytes, wire, sizeof(wire));
    CHECK(!ParseResponse(response.data(), response.size(), items, 4, results));
    wire[1].status = kStatusNullPointer;
    std::memcpy(response.data() + headerBytes, wire, sizeof(wire));
    CHECK(ParseResponse(response.data(), response.size(), items, 4, results));
    CHECK(results[1].status == kStatusNullPointer);

    // Invalid item definition: nonzero length needs an output buffer.
    items[0].outputBuffer = nullptr;
    CHECK(!ParseResponse(response.data(), response.size(), items, 4, results));
    items[0].outputBuffer = out0.data();

    // Invalid parent reference inside the response batch.
    items[1].parentIndex = 1;
    CHECK(!ParseResponse(response.data(), response.size(), items, 4, results));
    items[1].parentIndex = 0;
    return true;
}

bool TestCoalescedAppend() {
    using namespace atk_chain;
    std::array<std::uint8_t, 8> out[4]{};
    Item first[2]{};
    first[0].baseAddress = 0x400000ULL;
    first[0].hopCount = 1;
    first[0].offsets[0] = 0x20;
    first[0].finalLength = 8;
    first[0].outputBuffer = out[0].data();
    first[1].flags = kFlagVirtual | kFlagHasParent;
    first[1].parentIndex = 0;
    first[1].finalOffset = 0x10;
    first[1].finalLength = 8;
    first[1].outputBuffer = out[1].data();

    Item second[2]{};
    second[0].baseAddress = 0x500000ULL;
    second[0].hopCount = 1;
    second[0].offsets[0] = 0x30;
    second[0].finalLength = 8;
    second[0].outputBuffer = out[2].data();
    second[1].flags = kFlagVirtual | kFlagHasParent;
    second[1].parentIndex = 0;
    second[1].finalOffset = 0x18;
    second[1].finalLength = 8;
    second[1].outputBuffer = out[3].data();

    std::vector<Item> combined;
    CHECK(AppendCoalescedBatch(first, 2, &combined));
    CHECK(AppendCoalescedBatch(second, 2, &combined));
    CHECK(combined.size() == 4);
    CHECK(combined[1].parentIndex == 0);
    CHECK(combined[2].parentIndex == 0);
    CHECK(combined[3].parentIndex == 2);
    CHECK(combined[3].outputBuffer == out[3].data());

    std::vector<std::uint8_t> request;
    CHECK(BuildRequest(combined.data(), combined.size(), 0x10000ULL,
                       &request));
    WireRequestHeader header{};
    std::memcpy(&header, request.data(), sizeof(header));
    CHECK(header.itemCount == 4);
    CHECK(header.totalFinalBytes == 32);

    Item invalid[2]{};
    invalid[0].finalLength = 4;
    invalid[0].outputBuffer = out[0].data();
    invalid[1].flags = kFlagVirtual | kFlagHasParent;
    invalid[1].parentIndex = 1;
    invalid[1].finalLength = 4;
    invalid[1].outputBuffer = out[1].data();
    const std::size_t before = combined.size();
    CHECK(!AppendCoalescedBatch(invalid, 2, &combined));
    CHECK(combined.size() == before);

    std::vector<Item> full(kMaxItems);
    CHECK(!AppendCoalescedBatch(first, 2, &full));
    return true;
}

bool TestBoneBatchHelpers() {
    using namespace bone_batch;

    CHECK(kBoneCount == 65u);
    CHECK(kBoneBlockBytes == 0xC30u);

    const WeaponBlockLayout layout =
        ResolveWeaponBlockLayout(0x610ULL, 0x8F0ULL, 0x6A0ULL);
    CHECK(layout.valid);
    CHECK(layout.base == 0x610ULL);
    CHECK(layout.size == 0x2E8u);
    CHECK(!ResolveWeaponBlockLayout(0, 0x8F0ULL, 0x6A0ULL).valid);
    CHECK(!ResolveWeaponBlockLayout(0x610ULL, 0, 0x6A0ULL).valid);
    CHECK(!ResolveWeaponBlockLayout(0x10ULL, 0x500ULL, 0x20ULL).valid);
    CHECK(!ResolveWeaponBlockLayout(UINT64_MAX - 3u, 0x8ULL, 0x10ULL).valid);

    CHECK(MaskUserPointer(0x123456789ABCDEF0ULL) == 0x789ABCDEF0ULL);
    CHECK(IsValidUserPointer(0x1000000ULL));
    CHECK(!IsValidUserPointer(0xFFFFFFULL));
    CHECK(!IsValidUserPointer(0x1000004ULL));
    CHECK(IsValidUserPointer(0x7FFFFFF00000ULL));
    CHECK(!IsValidUserPointer(0x7FFFFFF01000ULL));
    CHECK(IsPlausibleUserAddress(0x10000ULL));
    CHECK(!IsPlausibleUserAddress(0xFFFFULL));
    CHECK(!IsPlausibleUserAddress(0x800000000000ULL));

    const std::uint64_t expectedPointer = 0x4000000000ULL;
    const std::uint64_t rawPointer =
        (0xABCDEULL << 40) | expectedPointer;
    CHECK(MaskPointerAfterRead(false, rawPointer) == 0u);
    CHECK(MaskPointerAfterRead(true, rawPointer) == expectedPointer);
    CHECK(MaskPointerAfterRead(
        true, (0xABCULL << 40) | 0xFFFFULL) == 0u);
    CHECK(MaskPointerAfterRead(true, 0x800000000000ULL) == 0u);
    CHECK(MaskPointerAfterRead(true, 0x10000ULL) == 0x10000ULL);

    std::uint64_t resolvedPointer = 0xDEADULL;
    CHECK(!AcceptResolvedPointer(
        false, rawPointer, &resolvedPointer));
    CHECK(resolvedPointer == 0xDEADULL);
    CHECK(!AcceptResolvedPointer(true, rawPointer, nullptr));
    CHECK(!AcceptResolvedPointer(
        true, (0xABCULL << 40) | 0xF0000ULL, &resolvedPointer));
    CHECK(!AcceptResolvedPointer(
        true, 0x800000000000ULL, &resolvedPointer));
    CHECK(!AcceptResolvedPointer(
        true, (0xABCULL << 40) | 0x4000000004ULL,
        &resolvedPointer));
    CHECK(AcceptResolvedPointer(
        true, rawPointer, &resolvedPointer));
    CHECK(resolvedPointer == expectedPointer);

    std::array<std::uint8_t, 16> output{};
    atk_chain::Item item{};
    CHECK(BuildDirectReadItem(0x400000ULL, output.data(),
                              static_cast<std::uint32_t>(output.size()), &item));
    CHECK(item.baseAddress == 0x400000ULL);
    CHECK(item.flags == atk_chain::kFlagVirtual);
    CHECK(item.hopCount == 0u);
    CHECK(item.finalOffset == 0);
    CHECK(item.finalLength == output.size());
    CHECK(item.outputBuffer == output.data());
    CHECK(atk_chain::IsValidItem(item));
    CHECK(!BuildDirectReadItem(0, output.data(),
                               static_cast<std::uint32_t>(output.size()), &item));
    CHECK(!BuildDirectReadItem(0x400000ULL, nullptr,
                               static_cast<std::uint32_t>(output.size()), &item));
    CHECK(!BuildDirectReadItem(0x400000ULL, output.data(), 0u, &item));
    CHECK(!BuildDirectReadItem(0x400000ULL, output.data(),
                               atk_chain::kMaxFinalBytes + 1u, &item));

    std::array<std::uint8_t, 0x2E8> block{};
    const std::uint64_t id = 0x1122334455667788ULL;
    const std::uint64_t nodes = 0x123456789ABCDEF0ULL;
    const std::uint64_t desc = 0xABCDE00000001234ULL;
    std::memcpy(block.data() + (0x610ULL - layout.base), &id, sizeof(id));
    std::memcpy(block.data() + (0x8F0ULL - layout.base), &nodes, sizeof(nodes));
    std::memcpy(block.data() + (0x6A0ULL - layout.base), &desc, sizeof(desc));
    std::uint64_t outId = 0, outNodes = 0, outDesc = 0;
    CHECK(ExtractWeaponBlockFields(
                                   block.data(),
                                   static_cast<std::uint32_t>(block.size()), layout,
                                   0x610ULL, 0x8F0ULL, 0x6A0ULL,
                                   &outId, &outNodes, &outDesc));
    CHECK(outId == id);
    CHECK(outNodes == MaskUserPointer(nodes));
    CHECK(outDesc == MaskUserPointer(desc));
    CHECK(!ExtractWeaponBlockFields(block.data(), 4u, layout,
                                    0x610ULL, 0x8F0ULL, 0x6A0ULL,
                                    &outId, &outNodes, &outDesc));
    CHECK(!ExtractWeaponBlockFields(
                                    block.data(),
                                    static_cast<std::uint32_t>(block.size()), layout,
                                    0x10ULL, 0x8F0ULL, 0x6A0ULL,
                                    &outId, &outNodes, &outDesc));

    WeaponFields fields;
    CHECK(!fields.AnyLoaded());
    fields.ApplyWeaponID(true, id);
    CHECK(fields.weaponIDLoaded);
    CHECK(fields.weaponID == id);
    CHECK(fields.AnyLoaded());
    fields.ApplyWeaponPartNodes(false, nodes);
    CHECK(!fields.weaponPartNodesLoaded);
    CHECK(fields.weaponPartNodes == 0u);
    fields.ApplyWeaponPartNodes(true, nodes);
    CHECK(fields.weaponPartNodesLoaded);
    CHECK(fields.weaponPartNodes == MaskUserPointer(nodes));
    fields.ApplyCurrentWeaponDesc(true, desc);
    CHECK(fields.currentWeaponDescLoaded);
    CHECK(fields.currentWeaponDesc == MaskUserPointer(desc));
    fields.ApplyWeaponID(false, 0xDEADULL);
    fields.ApplyWeaponPartNodes(false, 0u);
    fields.ApplyCurrentWeaponDesc(false, 0u);
    CHECK(fields.weaponID == id);
    CHECK(fields.weaponPartNodes == MaskUserPointer(nodes));
    CHECK(fields.currentWeaponDesc == MaskUserPointer(desc));

    WeaponFields blockFields;
    CHECK(ApplyWeaponBlockFields(
        &blockFields, block.data(),
        static_cast<std::uint32_t>(block.size()), layout,
        0x610ULL, 0x8F0ULL, 0x6A0ULL));
    CHECK(blockFields.weaponIDLoaded && blockFields.weaponID == id);
    CHECK(blockFields.weaponPartNodesLoaded &&
          blockFields.weaponPartNodes == MaskUserPointer(nodes));
    CHECK(blockFields.currentWeaponDescLoaded &&
          blockFields.currentWeaponDesc == MaskUserPointer(desc));
    CHECK(!ApplyWeaponBlockFields(
        nullptr, block.data(),
        static_cast<std::uint32_t>(block.size()), layout,
        0x610ULL, 0x8F0ULL, 0x6A0ULL));
    CHECK(!ApplyWeaponBlockFields(
        &blockFields, block.data(), 4u, layout,
        0x610ULL, 0x8F0ULL, 0x6A0ULL));
    CHECK(blockFields.weaponID == id);
    CHECK(blockFields.weaponPartNodes == MaskUserPointer(nodes));
    CHECK(blockFields.currentWeaponDesc == MaskUserPointer(desc));

    CHECK(!ShouldReadNodeWeaponId(0));
    CHECK(ShouldReadNodeWeaponId(0x400000ULL));
    CHECK(!ShouldReadDescWeaponId(0, 0));
    CHECK(ShouldReadDescWeaponId(0, 0x500000ULL));
    CHECK(!ShouldReadDescWeaponId(0x1234ULL, 0x500000ULL));
    CHECK(ResolveWeaponId(0x1111ULL, true, 0x2222ULL, false, 0) == 0x2222ULL);
    CHECK(ResolveWeaponId(0, true, 0x2222ULL, true, 0x3333ULL) == 0x2222ULL);
    CHECK(ResolveWeaponId(0x1111ULL, true, 0, true, 0x3333ULL) == 0x1111ULL);
    CHECK(ResolveWeaponId(0, true, 0, true, 0x3333ULL) == 0x3333ULL);
    CHECK(ResolveWeaponId(0x1111ULL, false, 0, false, 0) == 0x1111ULL);
    CHECK(ResolveWeaponId(0, false, 0, false, 0) == 0);

    atk_chain::Result okResult{};
    okResult.status = atk_chain::kStatusOk;
    okResult.bytesRead = item.finalLength;
    CHECK(ItemCompleted(true, item, okResult));
    CHECK(!ItemCompleted(false, item, okResult));
    okResult.status = atk_chain::kStatusReadFailed;
    CHECK(!ItemCompleted(true, item, okResult));
    okResult.status = atk_chain::kStatusOk;
    okResult.bytesRead = item.finalLength - 1u;
    CHECK(!ItemCompleted(true, item, okResult));
    return true;
}

bool TestVmExitResponseRebase() {
    using namespace atk_chain;
    // After the 32-byte transport header is stripped, the kernel
    // ATK_KERNEL_READ_CHAIN_RESP still reports DataSectionOffset measured from
    // the start of that header (48 + itemCount * 24).
    constexpr std::size_t kTransportHeader = 32u;
    constexpr std::size_t kDataOffset = 48u + sizeof(WireResult);
    std::vector<std::uint8_t> response(
        sizeof(WireResponseHeader) + sizeof(WireResult) + 8u, 0u);
    WireResponseHeader header{};
    header.itemCount = 1u;
    header.dataSectionOffset = static_cast<std::uint32_t>(kDataOffset);
    header.dataSectionLength = 8u;
    std::memcpy(response.data(), &header, sizeof(header));

    std::array<std::uint8_t, 8> out{};
    Item item{};
    item.baseAddress = 0x1000ULL;
    item.flags = kFlagPhysical;
    item.finalLength = 8u;
    item.outputBuffer = out.data();

    Result result{};
    CHECK(!ParseResponse(response.data(), response.size(), &item, 1u, &result));
    CHECK(RebaseVmExitChainResponse(response.data(), response.size()));

    WireResponseHeader rebased{};
    std::memcpy(&rebased, response.data(), sizeof(rebased));
    CHECK(rebased.dataSectionOffset == kDataOffset - kTransportHeader);

    WireResult wire{};
    wire.status = kStatusOk;
    wire.bytesRead = 8u;
    wire.dataOffset = 0u;
    std::memcpy(response.data() + sizeof(WireResponseHeader), &wire, sizeof(wire));
    std::memcpy(response.data() + rebased.dataSectionOffset, "12345678", 8);
    CHECK(ParseResponse(response.data(), response.size(), &item, 1u, &result));
    CHECK(result.status == kStatusOk);
    CHECK(result.bytesRead == 8u);
    CHECK(std::memcmp(out.data(), "12345678", 8) == 0);

    header.dataSectionOffset = 16u;
    std::memcpy(response.data(), &header, sizeof(header));
    CHECK(!RebaseVmExitChainResponse(response.data(), response.size()));
    return true;
}

bool TestVmExitChainBudget() {
    using namespace atk_chain;
    CHECK(kVmExitMaxItems == 64u);
    CHECK(VmExitChainDataBudget(0u) == 0u);
    CHECK(VmExitChainDataBudget(kVmExitMaxItems + 1u) == 0u);
    CHECK(VmExitChainDataBudget(1u) ==
          kVmExitMaxMailboxBytes - kVmExitTransportHeaderBytes -
              sizeof(WireResponseHeader) - sizeof(WireResult));
    for (std::size_t items = 1u; items <= kVmExitMaxItems; ++items) {
        const std::uint64_t total =
            kVmExitTransportHeaderBytes + sizeof(WireResponseHeader) +
            items * sizeof(WireResult) + VmExitChainDataBudget(items);
        CHECK(total == kVmExitMaxMailboxBytes);
    }
    return true;
}

bool TestVmExitDefaultDtb() {
    using namespace atk_chain;
    std::array<std::uint8_t, 8> out{};
    Item items[4]{};
    items[0].flags = kFlagVirtual;
    items[0].finalLength = 8u;
    items[0].outputBuffer = out.data();
    items[1].flags = kFlagVirtual | kFlagHasParent;
    items[1].parentIndex = 0;
    items[2].flags = kFlagPhysical;
    items[2].dtb = 0x20000ULL;
    constexpr std::uint64_t kDefaultDtb = 0x10000ULL;

    CHECK(!ApplyDefaultDtb(items, 4u, 0u));
    CHECK(items[0].dtb == 0u);
    CHECK(ApplyDefaultDtb(items, 4u, kDefaultDtb));
    CHECK(items[0].dtb == kDefaultDtb);
    CHECK(items[1].dtb == 0u);
    CHECK(items[2].dtb == 0x20000ULL);
    CHECK(items[3].dtb == kDefaultDtb);

    items[0].dtb = 0x30000ULL;
    CHECK(ApplyDefaultDtb(items, 4u, 0u));
    CHECK(items[0].dtb == 0x30000ULL);
    return true;
}

}  // namespace

int main() {
    CHECK(TestRequestLayout());
    CHECK(TestResponseParsing());
    CHECK(TestVmExitResponseRebase());
    CHECK(TestVmExitChainBudget());
    CHECK(TestVmExitDefaultDtb());
    CHECK(TestCoalescedAppend());
    CHECK(TestBoneBatchHelpers());
    if (g_failures != 0) {
        std::cerr << "AtkChainTests: " << g_failures << " failures\n";
        return 1;
    }
    std::cout << "AtkChainTests: all checks passed\n";
    return 0;
}
