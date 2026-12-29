#include "../Read/PositionReader.hpp"
#include "../Read/Positions.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <iostream>
#include <limits>
#include <string>
#include <unordered_map>
#include <vector>

namespace {
using Address = std::uint64_t;
using Block = std::array<std::uint8_t, 16>;
constexpr Address kBase = 0x140000000ULL;
constexpr Address kComponent = 0x200000ULL;
constexpr Address kTls = 0x300000ULL;

struct SparseMemory {
    std::unordered_map<Address, std::uint8_t> bytes;
    std::unordered_map<Address, std::size_t> reads;
    std::unordered_map<Address, std::function<void(SparseMemory&, std::size_t)>> hooks;

    template <class T>
    void put(Address address, const T& value) {
        std::array<std::uint8_t, sizeof(T)> raw{};
        std::memcpy(raw.data(), &value, sizeof(value));
        putBytes(address, raw.data(), raw.size());
    }

    void putBytes(Address address, const std::uint8_t* data, std::size_t size) {
        for (std::size_t i = 0; i < size; ++i) bytes[address + i] = data[i];
    }

    void putBytes(Address address, std::initializer_list<std::uint8_t> data) {
        std::size_t i = 0;
        for (const auto value : data) bytes[address + i++] = value;
    }

    template <std::size_t N>
    void putBytes(Address address, const std::array<std::uint8_t, N>& data) {
        putBytes(address, data.data(), data.size());
    }

    bool read(Address address, void* output, std::size_t size) {
        const auto count = ++reads[address];
        const auto hook = hooks.find(address);
        if (hook != hooks.end()) hook->second(*this, count);
        if (!output || !size) return false;
        auto* out = static_cast<std::uint8_t*>(output);
        for (std::size_t i = 0; i < size; ++i) {
            const auto it = bytes.find(address + i);
            if (it == bytes.end()) return false;
            out[i] = it->second;
        }
        return true;
    }

    dfposition::Reader reader() {
        return [this](Address address, void* output, std::size_t size) {
            return read(address, output, size);
        };
    }
};

// Emulates the cached reader's chainPrefetch hook: follows pointer chains
// against SparseMemory and exposes successful final spans to the reader.
struct ChainCacheReader {
    SparseMemory* memory = nullptr;
    std::unordered_map<Address, std::vector<std::uint8_t>> spans;
    int chainCalls = 0;
    int chainItems = 0;
    int chainParentItems = 0;

    static bool AddSigned(Address base, std::int64_t offset, Address& out) {
        if (offset >= 0) {
            const Address delta = static_cast<Address>(offset);
            if (base > UINT64_MAX - delta) return false;
            out = base + delta;
        } else {
            const Address delta = static_cast<Address>(-(offset + 1)) + 1u;
            if (base < delta) return false;
            out = base - delta;
        }
        return true;
    }
    static bool Canonical(Address address) {
        const Address top = address >> 47;
        return top == 0u || top == 0x1FFFFULL;
    }
    bool Read(Address address, void* output, std::size_t size) {
        for (const auto& entry : spans) {
            const Address base = entry.first;
            const auto& bytes = entry.second;
            if (address < base) continue;
            const Address offset = address - base;
            if (offset > bytes.size() || size > bytes.size() - offset) continue;
            std::memcpy(output, bytes.data() + offset, size);
            return true;
        }
        return memory->read(address, output, size);
    }
    dfposition::Reader reader() {
        dfposition::Reader r;
        r.fn = [this](Address address, void* output, std::size_t size) {
            return Read(address, output, size);
        };
        r.invalidate = [this]() { spans.clear(); };
        r.invalidateAll = [this]() { spans.clear(); };
        r.chainPrefetch = [this](const dfposition::ReadChain* chains,
                                 std::size_t count) {
            ++chainCalls;
            struct Outcome {
                bool ok = false;
                Address resolved = 0;
            };
            std::vector<Outcome> outcomes(count);
            for (std::size_t i = 0; i < count; ++i) {
                ++chainItems;
                const auto& chain = chains[i];
                if (chain.finalLength > 0x10000u ||
                    chain.hopCount > dfposition::kMaxReadChainHops) {
                    continue;
                }
                Address address = 0;
                Address startAddress = chain.base;
                if (chain.parentIndex >= 0) {
                    if (static_cast<std::size_t>(chain.parentIndex) >= i ||
                        !outcomes[static_cast<std::size_t>(chain.parentIndex)].ok) {
                        continue;
                    }
                    ++chainParentItems;
                    address = outcomes[static_cast<std::size_t>(chain.parentIndex)].resolved;
                    startAddress = address;
                } else {
                    if (chain.parentIndex != -1) continue;
                    address = chain.base;
                }
                bool ok = true;
                Address firstReadAddress = 0;
                for (std::uint32_t hop = 0; hop < chain.hopCount; ++hop) {
                    Address readAddress = 0;
                    if (!AddSigned(address, chain.offsets[hop], readAddress)) {
                        ok = false;
                        break;
                    }
                    if (hop == 0) firstReadAddress = readAddress;
                    Address next = 0;
                    if (!memory->read(readAddress, &next, sizeof(next)) ||
                        next == 0 || !Canonical(next)) {
                        ok = false;
                        break;
                    }
                    address = next;
                }
                if (!ok) continue;
                Address finalAddress = 0;
                if (!AddSigned(address, chain.finalOffset, finalAddress)) continue;
                outcomes[i] = Outcome{true, finalAddress};
                if (chain.finalLength == 0) continue;
                std::vector<std::uint8_t> bytes(chain.finalLength);
                if (!memory->read(finalAddress, bytes.data(), bytes.size())) {
                    continue;
                }
                spans[finalAddress] = std::move(bytes);
                // Mirror ATK ChainPrefetch: a one-hop read ending at
                // FinalOffset 0 observed the raw pointer at the hop address.
                if (chain.hopCount == 1 && chain.finalOffset == 0) {
                    std::vector<std::uint8_t> raw(sizeof(finalAddress));
                    std::memcpy(raw.data(), &finalAddress, sizeof(finalAddress));
                    spans[firstReadAddress] = std::move(raw);
                }
            }
        };
        return r;
    }
};

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::cerr << "  CHECK failed: " #condition " (line " << __LINE__ << ")\n"; \
        return false; \
    } \
} while (false)

bool EqualBlock(const dfposition::Block& actual, const Block& expected) {
    return actual.bytes == expected;
}

bool EqualBlock(const position_20261105::Block& actual, const Block& expected) {
    return actual == expected;
}

void PutPosition(SparseMemory& memory, Address component, float x, float y, float z, float w = 0.0f) {
    Block block{};
    std::memcpy(block.data() + 0, &x, sizeof(x));
    std::memcpy(block.data() + 4, &y, sizeof(y));
    std::memcpy(block.data() + 8, &z, sizeof(z));
    std::memcpy(block.data() + 12, &w, sizeof(w));
    memory.putBytes(component + game_positions::PositionOffset, block);
}

void PutVersionFixture(SparseMemory& memory, bool valid = true) {
    if (!valid) return;
    memory.put<std::uint16_t>(kBase, 0x5A4D);
    memory.put<std::int32_t>(kBase + 0x3C, 0x100);
    memory.put<std::uint32_t>(kBase + 0x100, 0x4550);
    memory.put<std::uint16_t>(kBase + 0x104, 0x8664);
    memory.putBytes(kBase + position_current::DispatcherRva,
                    {0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x44, 0x0F, 0xB6, 0x4A, 0x03});
    memory.put<Address>(kBase + position_current::SnapshotAccessorSlotRva,
                        kBase + position_current::SnapshotAccessorRva);
    memory.putBytes(kBase + position_current::SnapshotAccessorRva, {0x48, 0x8B, 0x01, 0xC3});
}

bool TestFixedBackendVectors() {
    const Block input{0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17,
                      0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F};
    const auto out8 = position_20261105::DecodeBackend3187660(
        input, 0x0123456789ABCDEFULL, std::uint64_t(8) << 48);
    const auto out16 = position_20261105::DecodeBackend3187660(
        input, 0x0123456789ABCDEFULL, std::uint64_t(16) << 48);
    CHECK(EqualBlock(out8, Block{0x71, 0x04, 0x7D, 0x28, 0x5E, 0x2B, 0x60, 0x69,
                                 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F}));
    CHECK(EqualBlock(out16, Block{0x71, 0x04, 0x7D, 0x28, 0x5E, 0x2B, 0x60, 0x69,
                                  0x5F, 0xD1, 0x37, 0x60, 0x50, 0x8B, 0x06, 0x2F}));

    const Block keyInput{0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
                         0x88, 0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF};
    const auto key0 = position_20261105::DecodeBackend3187660(keyInput, 0, std::uint64_t(8) << 48);
    const auto key1 = position_20261105::DecodeBackend3187660(keyInput, 1, std::uint64_t(8) << 48);
    CHECK(EqualBlock(key0, Block{0x4E, 0x83, 0xA4, 0x23, 0x09, 0x10, 0x66, 0x9C,
                                  0x88, 0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF}));
    CHECK(EqualBlock(key1, Block{0x7B, 0x8E, 0xAE, 0x92, 0xCB, 0xBB, 0xED, 0x12,
                                  0x88, 0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF}));
    CHECK(key0 != key1);
    return true;
}

bool TestKeyChainStatuses() {
    const Address context = 0x400000ULL;
    const Address node = 0x410000ULL;
    SparseMemory negative;
    negative.put<Address>(context + 0x10, node);
    negative.put<std::uint64_t>(node, 0x1122334455667788ULL);
    negative.put<std::int32_t>(context + 0x18, -1);
    auto result = position_20261105::ReadKey3189410(negative.reader(), context);
    CHECK(result.status == position_20261105::KeyStatus::Ok);
    CHECK(result.key == 0x1122334455667788ULL);
    CHECK(result.count == -1);

    SparseMemory cycle;
    cycle.put<Address>(context + 0x10, node);
    cycle.put<std::uint64_t>(node, 0x55ULL);
    cycle.put<Address>(node + 8, node);
    cycle.put<std::int32_t>(context + 0x18, 2);
    result = position_20261105::ReadKey3189410(cycle.reader(), context);
    CHECK(result.status == position_20261105::KeyStatus::Cycle);
    CHECK(result.key == 0);

    SparseMemory changed;
    const Address next = 0x420000ULL;
    changed.put<Address>(context + 0x10, node);
    changed.put<std::uint64_t>(node, 0x55ULL);
    changed.put<Address>(node + 8, next);
    changed.put<std::uint32_t>(next, 1);
    changed.put<std::uint32_t>(next + 4, 2);
    changed.put<std::int32_t>(context + 0x18, 2);
    changed.hooks[context + 0x18] = [context](SparseMemory& memory, std::size_t readCount) {
        if (readCount == 2) memory.put<std::int32_t>(context + 0x18, 3);
    };
    result = position_20261105::ReadKey3189410(changed.reader(), context);
    CHECK(result.status == position_20261105::KeyStatus::CountChanged);
    CHECK(result.key == 0);

    SparseMemory failed;
    failed.put<Address>(context + 0x10, node);
    failed.put<std::int32_t>(context + 0x18, 1);
    result = position_20261105::ReadKey3189410(failed.reader(), context);
    CHECK(result.status == position_20261105::KeyStatus::ReadFailed);
    CHECK(result.key == 0);
    return true;
}

bool TestPlainPositionAndValidation() {
    SparseMemory memory;
    const auto reader = memory.reader();
    memory.putBytes(kComponent + game_positions::HandlerOffset, {0, 0, 0, 0});
    PutPosition(memory, kComponent, 0.0f, 12.5f, 0.0f);
    game_positions::PositionReader position(reader, kBase);
    auto result = position.Decode(kComponent);
    CHECK(result.ok);
    CHECK(std::string(result.reason) == "plaintext");
    CHECK(result.value.xyz()[0] == 0.0f && result.value.xyz()[1] == 12.5f);

    memory.putBytes(kComponent + game_positions::HandlerOffset, {0xFF, 0xFF, 1, 0});
    result = position.Decode(kComponent);
    CHECK(result.ok);
    CHECK(std::string(result.reason) == "plaintext");

    PutPosition(memory, kComponent, 0.0f, 0.0f, 0.0f);
    result = position.Decode(kComponent);
    CHECK(!result.ok && std::string(result.reason) == "zero position");

    const float nan = std::numeric_limits<float>::quiet_NaN();
    PutPosition(memory, kComponent, nan, 1.0f, 0.0f);
    result = position.Decode(kComponent);
    CHECK(!result.ok && std::string(result.reason) == "non-finite position");

    PutPosition(memory, kComponent, 1.0f, 2.0f, 3.0f);
    const auto mutationRead = memory.reads[kComponent + game_positions::HandlerOffset] + 2;
    memory.hooks[kComponent + game_positions::HandlerOffset] =
        [mutationRead](SparseMemory& changedMemory, std::size_t readCount) {
            if (readCount == mutationRead) changedMemory.putBytes(kComponent + game_positions::HandlerOffset,
                                                                   {0x01, 0x00, 0, 0});
        };
    result = position.Decode(kComponent);
    CHECK(!result.ok && std::string(result.reason) == "handler changed during read");
    return true;
}

bool TestVersionAndCurrentDirectRoute() {
    SparseMemory mismatch;
    mismatch.putBytes(kComponent + game_positions::HandlerOffset, {0x34, 0x12, 1, 0});
    PutPosition(mismatch, kComponent, 1.0f, 2.0f, 3.0f);
    game_positions::PositionReader position(mismatch.reader(), kBase);
    auto result = position.Decode(kComponent);
    CHECK(!result.ok && std::string(result.reason) == "version_mismatch");

    SparseMemory direct;
    direct.putBytes(kComponent + game_positions::HandlerOffset, {0x34, 0x12, 1, 0});
    const Block input{0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
                      0x88, 0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF};
    direct.putBytes(kComponent + game_positions::PositionOffset, input);
    result = position_new::DecodeCurrentValue(direct.reader(), kBase, kComponent);
    CHECK(result.ok && result.transformed);
    CHECK(std::string(result.reason) == "direct-index");
    CHECK(EqualBlock(result.value, Block{0x89, 0x4E, 0x2A, 0xD3, 0x7F, 0x04, 0x1E, 0xAA,
                                         0x88, 0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF}));
    return true;
}

struct FastFixture {
    SparseMemory memory;
    Address base = kBase;
    Address root = kComponent;
    Address tls = kTls;
    Address bank = kBase + position_current::BankBaseRva;
    Address table = 0x500000ULL;
    Address context = 0x600000ULL;
    Address descriptor = 0x700000ULL;
    Address node = 0x710000ULL;
    std::uint32_t index = 0x1234;
};

void SetupFast(FastFixture& fixture, std::uint8_t descriptorFlag, std::uint64_t key) {
    auto& m = fixture.memory;
    m.putBytes(fixture.root + game_positions::HandlerOffset, {0x34, 0x12, 1, 1});
    m.putBytes(fixture.root + game_positions::PositionOffset,
               {0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
                0x88, 0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF});
    m.put<std::uint8_t>(fixture.bank + position_current::BankCallbackFlagOffset, 0);
    m.put<Address>(fixture.base + position_current::BackendGlobalRva,
                   fixture.base + position_current::ExpectedBackendRva);
    m.put<Address>(fixture.bank + position_current::ContextPrimaryOffset, fixture.context);
    m.put<std::uint8_t>(fixture.context + 0x0C, 0);
    m.put<std::uint8_t>(fixture.context + 0x1C, 0);
    m.put<Address>(fixture.tls + 0x80, 0x720000ULL);
    m.put<Address>(fixture.bank + position_current::MetadataTablesOffset, fixture.table);
    const Address record = fixture.table + 0x28ULL * (fixture.index & 0xFFF);
    m.put<std::uint16_t>(record + 8, 8);
    m.put<Address>(record + 0x18, fixture.descriptor);
    m.put<std::uint8_t>(fixture.descriptor + 3, descriptorFlag);
    if (descriptorFlag & 4) {
        m.put<Address>(fixture.context + 0x10, fixture.node);
        m.put<std::int32_t>(fixture.context + 0x18, 1);
        m.put<std::uint64_t>(fixture.node, key);
    }
}

bool TestFastFlagAndBackendRouting() {
    FastFixture unchanged;
    SetupFast(unchanged, 0, 0);
    auto result = position_new::DecodeFastInline(unchanged.memory.reader(), unchanged.base,
                                              unchanged.root, unchanged.tls);
    CHECK(result.ok && !result.transformed);
    CHECK(std::string(result.reason) == "fast-inline unchanged (candidate)");
    CHECK(EqualBlock(result.value, Block{0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
                                         0x88, 0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF}));

    FastFixture encrypted;
    SetupFast(encrypted, 4, 0);
    result = position_new::DecodeFastInline(encrypted.memory.reader(), encrypted.base,
                                         encrypted.root, encrypted.tls);
    CHECK(result.ok && result.transformed);
    CHECK(EqualBlock(result.value, Block{0x4E, 0x83, 0xA4, 0x23, 0x09, 0x10, 0x66, 0x9C,
                                         0x88, 0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF}));
    return true;
}

struct SnapshotFixture {
    SparseMemory memory;
    Address base = kBase;
    Address root = kComponent;
    Address bank = kBase + position_current::BankBaseRva;
    Address table = 0x800000ULL;
    Address metadata = 0x900000ULL;
    Address context = 0xA00000ULL;
    Address node = 0xA10000ULL;
    Address node2 = 0xA20000ULL;
    Address contextVtable = 0xA30000ULL;
    std::uint32_t index = 0x1234;

    Address frame(std::uint32_t generation) const {
        return bank + position_current::FrameBaseOffset + position_current::FrameStride * (generation & 3);
    }
};

void SetupSnapshot(SnapshotFixture& fixture, std::uint32_t generation, std::uint64_t key,
                   std::int32_t count = 1) {
    auto& m = fixture.memory;
    m.putBytes(fixture.root + game_positions::HandlerOffset, {0x34, 0x12, 1, 1});
    m.putBytes(fixture.root + game_positions::PositionOffset,
               {0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
                0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77});
    m.put<Address>(fixture.base + position_current::BackendGlobalRva,
                   fixture.base + position_current::ExpectedBackendRva);
    m.put<Address>(fixture.base + position_current::ExpectedBackendRva, fixture.contextVtable);
    m.put<Address>(fixture.contextVtable + 0x30, fixture.base + position_current::BackendCoreRva);
    const Address accessor = fixture.base + position_current::SnapshotAccessorRva;
    m.put<Address>(fixture.base + position_current::SnapshotAccessorSlotRva, accessor);
    m.putBytes(accessor, {0x48, 0x8B, 0x01, 0xC3});

    m.put<std::uint32_t>(fixture.bank + position_current::FrameGenerationOffset, generation);
    m.put<std::uint8_t>(fixture.bank + position_current::BankCallbackFlagOffset, 0);
    m.put<Address>(fixture.bank + position_current::ContextPrimaryOffset, fixture.context);
    const Address frame = fixture.frame(generation);
    m.putBytes(frame, std::array<std::uint8_t, position_current::FrameStride>{});
    m.put<std::int32_t>(frame, 1);
    m.put<Address>(frame + 8, fixture.table);
    m.put<Address>(frame + 0x28, fixture.context);
    m.put<std::uint8_t>(frame + 0x3C, 0);
    const Address entry = fixture.table + 0x10ULL * (fixture.index & 0xFFF);
    m.putBytes(entry, {0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
                       1, 0, 0, 0, 0, 0, 0, 0});
    m.put<Address>(fixture.bank + position_current::MetadataTablesOffset, fixture.metadata);
    const Address record = fixture.metadata + 0x28ULL * (fixture.index & 0xFFF);
    m.putBytes(record, std::array<std::uint8_t, 0x28>{});
    m.put<Address>(record, fixture.root + game_positions::PositionOffset);
    m.put<std::uint16_t>(record + 8, 16);
    m.put<Address>(record + 0x18, fixture.root + game_positions::HandlerOffset);
    m.putBytes(fixture.context, std::array<std::uint8_t, 0x30>{});
    m.put<Address>(fixture.context, fixture.contextVtable);
    m.put<Address>(fixture.contextVtable + 8, 0xA40000ULL);
    m.put<Address>(fixture.context + 0x10, fixture.node);
    m.put<std::int32_t>(fixture.context + 0x18, count);
    m.putBytes(fixture.node, std::array<std::uint8_t, 16>{});
    m.put<std::uint64_t>(fixture.node, key);
}

bool TestSnapshotDoubleSampleMetadataAndGeneration() {
    SnapshotFixture fixture;
    SetupSnapshot(fixture, 0, 0);
    position_new::ExternalSnapshotDecoder decoder(fixture.memory.reader(), fixture.base);
    auto result = decoder.Decode(fixture.root, 4);
    if (!result.ok) std::cerr << "  snapshot result: " << result.reason << " attempts=" << result.sample_attempts << "\\n";
    CHECK(result.ok && result.transformed);
    CHECK(std::string(result.reason) == "snapshot-key-double-sampled");
    CHECK(result.sample_attempts == 2 && result.generation == 0 && result.key == 0);

    const Address record = fixture.metadata + 0x28ULL * (fixture.index & 0xFFF);
    fixture.memory.put<Address>(record, fixture.root + game_positions::PositionOffset + 8);
    position_new::ExternalSnapshotDecoder wrongOwner(fixture.memory.reader(), fixture.base);
    result = wrongOwner.Decode(fixture.root, 4);
    CHECK(!result.ok);
    CHECK(std::string(result.reason).find("metadata entry") != std::string::npos);

    fixture.memory.put<Address>(record, fixture.root + game_positions::PositionOffset);
    fixture.memory.put<Address>(record + 0x18, fixture.root + game_positions::HandlerOffset + 8);
    position_new::ExternalSnapshotDecoder wrongDescriptor(fixture.memory.reader(), fixture.base);
    result = wrongDescriptor.Decode(fixture.root, 4);
    CHECK(!result.ok);
    CHECK(std::string(result.reason).find("metadata entry") != std::string::npos);

    fixture.memory.put<Address>(record + 0x18, fixture.root + game_positions::HandlerOffset);
    SetupSnapshot(fixture, 1, 2);
    result = decoder.Decode(fixture.root, 4);
    CHECK(result.ok && result.generation == 1 && result.key == 2);

    SetupSnapshot(fixture, 1, 0x1234);
    position_new::ExternalSnapshotDecoder fresh(fixture.memory.reader(), fixture.base);
    result = fresh.Decode(fixture.root, 4);
    CHECK(result.ok && result.key == 0x1234);

    // A snapshot generation change invalidates the confirmed key sample.
    SetupSnapshot(fixture, 1, 0);
    PutVersionFixture(fixture.memory);
    game_positions::PositionReader position(fixture.memory.reader(), fixture.base);
    result = position.Decode(fixture.root);
    CHECK(result.ok && result.key == 0);
    SetupSnapshot(fixture, 2, 0x1234);
    result = position.Decode(fixture.root);
    CHECK(result.ok && result.key == 0x1234);
    return true;
}

bool TestSnapshotCountChangeAtAddress() {
    SnapshotFixture fixture;
    SetupSnapshot(fixture, 0, 0, 1);
    fixture.memory.put<Address>(fixture.node + 8, fixture.node2);
    fixture.memory.put<std::uint32_t>(fixture.node2, 1);
    fixture.memory.put<std::uint32_t>(fixture.node2 + 4, 2);
    fixture.memory.hooks[fixture.context + 0x10] =
        [&fixture](SparseMemory& memory, std::size_t readCount) {
            if (readCount == 2) memory.put<std::int32_t>(fixture.context + 0x18, 2);
        };
    position_new::ExternalSnapshotDecoder decoder(fixture.memory.reader(), fixture.base);
    const auto result = decoder.Decode(fixture.root, 4);
    CHECK(result.ok);
    CHECK(result.sample_attempts >= 3);
    CHECK(result.key != 0);
    return true;
}

struct ShadowFixture {
    static constexpr Address kRegionBase = 0x30000000ULL;
    static constexpr Address kManager = 0x19D680000ULL;
    static constexpr std::uint64_t kSalt = 0x1122334455667788ULL;
    static constexpr std::uint64_t kMac = 0xFEDCBA9876543210ULL;
    static constexpr std::uint64_t kAnchor = 0x123456789ABCULL;
    static constexpr std::uint64_t kEncodedManager = 0xCE7D8FB04970738CULL;

    std::vector<std::uint8_t> region = std::vector<std::uint8_t>(0x200000, 0);
    std::vector<std::uint8_t> manager =
        std::vector<std::uint8_t>(position_shadow::ManagerKeySaltOffset + 8, 0);
    Address callback_entry = 0;
    Address callback_offset = 0;
    Address self_offset = 0;
    Address aes_offset = 0;
    Address map_offset = 0;
    Address manager_field_offset = 0;

    static void Put(std::vector<std::uint8_t>& buf, std::size_t off,
                    const void* src, std::size_t size) {
        std::memcpy(buf.data() + off, src, size);
    }

    template <class T>
    static void PutValue(std::vector<std::uint8_t>& buf, std::size_t off,
                         T value) {
        Put(buf, off, &value, sizeof(value));
    }

    void Setup(bool moved) {
        callback_offset =
            moved ? 0x7A120ULL : position_shadow::CallbackEntryOffset;
        self_offset = moved ? position_shadow::SelfBaseOffset + 0x8000ULL
                            : position_shadow::SelfBaseOffset;
        aes_offset = moved ? position_shadow::AesConstantsOffset + 0x1000ULL
                           : position_shadow::AesConstantsOffset;
        map_offset = moved ? position_shadow::CategorySlotMapOffset + 0x2000ULL
                           : position_shadow::CategorySlotMapOffset;
        manager_field_offset =
            moved ? self_offset + 0x2A0ULL
                  : position_shadow::EncodedManagerOffset;
        callback_entry = kRegionBase + callback_offset;

        PutValue<std::uint64_t>(region, self_offset, kRegionBase);
        region[self_offset + 0x50] = 1;
        region[self_offset + 0x51] = 1;
        PutValue<std::uint32_t>(region, self_offset - 0x20, 1);
        PutValue<std::uint64_t>(region, self_offset - 0x28, kAnchor);
        PutValue<std::uint64_t>(region, self_offset - 0x10, 0);
        PutValue<std::uint64_t>(region, self_offset - 0x8, kMac);
        PutValue<std::uint64_t>(region, manager_field_offset, kEncodedManager);

        PutValue<std::uint32_t>(region, aes_offset - 0x10, 0xFFFFFFFFu);
        PutValue<std::uint32_t>(region, aes_offset - 0x0C, 0xB7u);
        Put(region, aes_offset, position_shadow::layout_scan::kAesPrefix.data(),
            position_shadow::layout_scan::kAesPrefix.size());

        for (std::size_t i = 0; i < position_shadow::CategoryCount; ++i) {
            const std::uint64_t slot =
                i == 0 ? 0x32ULL
                       : static_cast<std::uint64_t>((i * 7u) % 0x32u);
            PutValue<std::uint64_t>(region, map_offset + i * 8u, slot);
        }
        PutValue<std::uint64_t>(manager, position_shadow::ManagerKeySaltOffset,
                                kSalt);
    }

    dfposition::Reader reader() {
        return [this](Address address, void* output, std::size_t size) {
            if (address == kBase + position_current::CallbackSlotRva &&
                size == sizeof(callback_entry)) {
                std::memcpy(output, &callback_entry, sizeof(callback_entry));
                return true;
            }
            if (address >= kRegionBase &&
                address - kRegionBase <= region.size() &&
                size <= region.size() - (address - kRegionBase)) {
                std::memcpy(output, region.data() + (address - kRegionBase),
                            size);
                return true;
            }
            if (address >= kManager && address - kManager <= manager.size() &&
                size <= manager.size() - (address - kManager)) {
                std::memcpy(output, manager.data() + (address - kManager),
                            size);
                return true;
            }
            return false;
        };
    }
};

bool TestSnapshotWithChainPrefetchHook() {
    SnapshotFixture fixture;
    SetupSnapshot(fixture, 0, 0);
    ChainCacheReader chain;
    chain.memory = &fixture.memory;
    const auto reader = chain.reader();
    position_new::ExternalSnapshotDecoder decoder(reader, fixture.base);
    const auto result = decoder.Decode(fixture.root, 4);
    if (!result.ok) {
        std::cerr << "  chain snapshot result: " << result.reason
                  << " attempts=" << result.sample_attempts << "\n";
    }
    CHECK(result.ok && result.transformed);
    CHECK(std::string(result.reason) == "snapshot-key-double-sampled");
    CHECK(result.key == 0);
    CHECK(chain.chainCalls > 0);
    CHECK(chain.chainItems >= 6);
    CHECK(chain.chainParentItems > 0);

    // Multi-node key chains still work when only the first node came from the
    // chain prefetch.
    SetupSnapshot(fixture, 0, 0, 2);
    fixture.memory.put<Address>(fixture.node + 8, fixture.node2);
    fixture.memory.put<std::uint64_t>(fixture.node2, 0x1122334455667788ULL);
    chain.spans.clear();
    position_new::ExternalSnapshotDecoder multi(reader, fixture.base);
    const auto multiResult = multi.Decode(fixture.root, 4);
    CHECK(multiResult.ok);
    CHECK(multiResult.key != 0);
    return true;
}

bool TestCurrentValueBankRouteWithChainPrefetch() {
    SnapshotFixture fixture;
    SetupSnapshot(fixture, 0, 0x1234);
    // Keep the encrypted handler branch (bit 0) while marking the descriptor
    // as transformed (bit 2), so DecodeCurrentValue loads the bank route.
    fixture.memory.putBytes(fixture.root + game_positions::HandlerOffset,
                            {0x34, 0x12, 1, 5});
    ChainCacheReader chain;
    chain.memory = &fixture.memory;
    const auto result = position_new::DecodeCurrentValue(
        chain.reader(), fixture.base, fixture.root);
    if (!result.ok) {
        std::cerr << "  current-value result: " << result.reason << "\n";
    }
    CHECK(result.ok && result.transformed);
    CHECK(std::string(result.reason) == "normal-bank-current-value");
    CHECK(chain.chainParentItems > 0);
    return true;
}

bool TestShadowSignatureFallback() {
    ShadowFixture hardcoded;
    hardcoded.Setup(false);
    auto hardcodedReader = hardcoded.reader();
    position_shadow::ShadowContext context;
    CHECK(context.Init(hardcodedReader, kBase));
    CHECK(context.valid && !context.layout.from_signature);
    CHECK(context.anon_base == ShadowFixture::kRegionBase);
    CHECK(context.manager_r13 == ShadowFixture::kManager);
    CHECK(context.key_salt == ShadowFixture::kSalt);
    CHECK(context.anchor_handle == ShadowFixture::kAnchor);
    CHECK(context.mac_tag == ShadowFixture::kMac);
    CHECK(context.path1_disabled == 0xFFFFFFFFu && context.fls_index == 0xB7u);
    CHECK(context.IsCurrent(hardcodedReader, kBase));

    ShadowFixture moved;
    moved.Setup(true);
    auto movedReader = moved.reader();
    position_shadow::ShadowContext movedContext;
    CHECK(movedContext.Init(movedReader, kBase));
    CHECK(movedContext.valid && movedContext.layout.from_signature);
    CHECK(movedContext.anon_base == ShadowFixture::kRegionBase);
    CHECK(movedContext.layout.callback_entry_offset == moved.callback_offset);
    CHECK(movedContext.layout.self_base_offset == moved.self_offset);
    CHECK(movedContext.layout.aes_constants_offset == moved.aes_offset);
    CHECK(movedContext.layout.category_slot_map_offset == moved.map_offset);
    CHECK(movedContext.layout.encoded_manager_offset ==
          moved.manager_field_offset);
    CHECK(movedContext.manager_r13 == ShadowFixture::kManager);
    CHECK(movedContext.key_salt == ShadowFixture::kSalt);
    CHECK(movedContext.anchor_handle == ShadowFixture::kAnchor);
    CHECK(movedContext.mac_tag == ShadowFixture::kMac);
    CHECK(movedContext.IsCurrent(movedReader, kBase));
    return true;
}

bool TestLayoutConstantsAndRootMask() {
    CHECK(game_positions::RootPointerMask == 0xFFFFFFFFFFULL);
    CHECK(game_positions::ActorRootOffset == 0x180ULL);
    CHECK(game_positions::ActorNameOffset == 0x1CULL);
    CHECK(game_positions::LevelActorsOffset == 0x98ULL);
    CHECK(game_positions::LevelActorCountOffset == 0xA0ULL);
    const Address raw = 0xAB00001234567890ULL;
    CHECK((raw & game_positions::RootPointerMask) == 0x1234567890ULL);
    return true;
}

bool TestProtectedPointerKeyLookupPolicy() {
    using GamePositions::DecideProtectedPointerKeyLookup;
    using GamePositions::ProtectedPointerKeyLookup;
    CHECK(DecideProtectedPointerKeyLookup(false, false, true) ==
          ProtectedPointerKeyLookup::Fallback);
    CHECK(DecideProtectedPointerKeyLookup(true, true, false) ==
          ProtectedPointerKeyLookup::Cached);
    CHECK(DecideProtectedPointerKeyLookup(true, false, false) ==
          ProtectedPointerKeyLookup::Fallback);
    CHECK(DecideProtectedPointerKeyLookup(true, false, true) ==
          ProtectedPointerKeyLookup::Discover);
    return true;
}

} // namespace

int main() {
    const std::array<std::pair<const char*, bool (*)()>, 12> tests{{
        {"fixed backend vectors", &TestFixedBackendVectors},
        {"key-chain statuses", &TestKeyChainStatuses},
        {"plain position and validation", &TestPlainPositionAndValidation},
        {"version and direct route", &TestVersionAndCurrentDirectRoute},
        {"fast flag and backend routing", &TestFastFlagAndBackendRouting},
        {"snapshot metadata and generation", &TestSnapshotDoubleSampleMetadataAndGeneration},
        {"snapshot count change", &TestSnapshotCountChangeAtAddress},
        {"snapshot with chain prefetch hook", &TestSnapshotWithChainPrefetchHook},
        {"current-value bank route with chain prefetch", &TestCurrentValueBankRouteWithChainPrefetch},
        {"layout constants and root mask", &TestLayoutConstantsAndRootMask},
        {"protected pointer key lookup policy", &TestProtectedPointerKeyLookupPolicy},
        {"shadow signature fallback", &TestShadowSignatureFallback},
    }};
    std::size_t passed = 0;
    for (const auto& test : tests) {
        std::cout << "[TEST] " << test.first << "\n";
        if (!test.second()) {
            std::cout << "[FAIL] " << test.first << "\n";
            return 1;
        }
        ++passed;
        std::cout << "[PASS] " << test.first << "\n";
    }
    std::cout << "All " << passed << " position tests passed.\n";
    return 0;
}
