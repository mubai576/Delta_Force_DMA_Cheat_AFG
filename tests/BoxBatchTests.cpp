#include "../Read/BoxBatch.h"

#include <cstdint>
#include <cstring>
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

void WriteU32(std::uint8_t* bytes, std::uint32_t value) {
    std::memcpy(bytes, &value, sizeof(value));
}

void WriteU64(std::uint8_t* bytes, std::uint64_t value) {
    std::memcpy(bytes, &value, sizeof(value));
}

void TestCountBounds() {
    using namespace box_batch;
    CHECK(!ValidLootingCount(0));
    CHECK(ValidLootingCount(1));
    CHECK(ValidLootingCount(99));
    CHECK(!ValidLootingCount(100));
    CHECK(!ValidLootingCount(-1));
    CHECK(!ValidItemCount(0));
    CHECK(ValidItemCount(1));
    CHECK(ValidItemCount(99));
    CHECK(!ValidItemCount(100));
    CHECK(!ValidItemCount(-1));
}

void TestSpanDecoding() {
    using namespace box_batch;
    std::uint8_t rep[kRepSpanLength]{};
    WriteU64(rep, 0x1234567890ABCDEFULL);
    WriteU32(rep + 8, 17u);
    const RepArraySpan span = DecodeRepArraySpan(rep);
    CHECK(span.data == 0x1234567890ABCDEFULL);
    CHECK(span.count == 17);

    std::uint8_t loot[kLootSpanLength]{};
    WriteU64(loot, 0x7FF000001000ULL);
    WriteU32(loot + 8, 3u);
    WriteU32(loot + 12, 4u);
    CHECK(DecodeLootingPointer(loot) == 0x7FF000001000ULL);
    CHECK(DecodeLootingCount(loot) == 3);

    CHECK(DecodeRepArraySpan(nullptr).data == 0u);
    CHECK(DecodeLootingPointer(nullptr) == 0u);
    CHECK(DecodeLootingCount(nullptr) == 0);

    // 整块失败后的窄读回退：span 成功优先
    RepArraySpan r = ResolveRepArraySpan(true, rep, true, 0x1111ULL, true, 99);
    CHECK(r.data == 0x1234567890ABCDEFULL && r.count == 17);
    // 整块失败 -> 指针/count 各自独立成功
    r = ResolveRepArraySpan(false, nullptr, true, 0x2222ULL, true, 8);
    CHECK(r.data == 0x2222ULL && r.count == 8);
    r = ResolveRepArraySpan(false, nullptr, true, 0x3333ULL, false, 8);
    CHECK(r.data == 0x3333ULL && r.count == 0);
    r = ResolveRepArraySpan(false, nullptr, false, 0x4444ULL, true, 6);
    CHECK(r.data == 0u && r.count == 6);
    r = ResolveRepArraySpan(false, nullptr, false, 0x4444ULL, false, 6);
    CHECK(r.data == 0u && r.count == 0);

    RepArraySpan l = ResolveLootingSpan(true, loot, true, 0x1111ULL, true, 99);
    CHECK(l.data == 0x7FF000001000ULL && l.count == 3);
    l = ResolveLootingSpan(false, nullptr, true, 0x5555ULL, true, 2);
    CHECK(l.data == 0x5555ULL && l.count == 2);
    l = ResolveLootingSpan(false, nullptr, false, 0x5555ULL, false, 2);
    CHECK(l.data == 0u && l.count == 0);
}

void TestItemIdentity() {
    using namespace box_batch;
    std::uint8_t meta[kMetaSpanLength]{};
    WriteU32(meta + kMetaIdOffset, 12u);
    WriteU32(meta + kMetaIdOffset + 4u, 34u);
    WriteU64(meta + kMetaGidOffset, 0x1122334455667788ULL);
    WriteU32(meta + kMetaCountOffset, 7u);

    std::string itemId;
    std::uint32_t itemCount = 0;
    CHECK(DecodeItemIdentity(meta, &itemId, &itemCount));
    CHECK(itemId == "120034");
    CHECK(itemCount == 7u);

    WriteU32(meta + kMetaCountOffset, 0u);
    CHECK(DecodeItemIdentity(meta, &itemId, &itemCount));
    CHECK(itemCount == 1u);

    // category == 0 过滤
    WriteU32(meta + kMetaIdOffset, 0u);
    CHECK(!DecodeItemIdentity(meta, &itemId, &itemCount));

    // sequence >= 10000 过滤
    WriteU32(meta + kMetaIdOffset, 3u);
    WriteU32(meta + kMetaIdOffset + 4u, 10000u);
    CHECK(!DecodeItemIdentity(meta, &itemId, &itemCount));

    WriteU32(meta + kMetaIdOffset + 4u, 9999u);
    CHECK(DecodeItemIdentity(meta, &itemId, &itemCount));
    CHECK(itemId == "39999");

    // 44B 整块失败后的分部解析：idRaw 失败 -> 无效；count 失败 -> 归一化为 1
    const std::uint64_t idRaw =
        static_cast<std::uint64_t>(12u) |
        (static_cast<std::uint64_t>(34u) << 32);
    CHECK(DecodeItemIdentityParts(true, idRaw, true, 5u, &itemId,
                                  &itemCount));
    CHECK(itemId == "120034" && itemCount == 5u);
    CHECK(DecodeItemIdentityParts(true, idRaw, false, 5u, &itemId,
                                  &itemCount));
    CHECK(itemId == "120034" && itemCount == 1u);
    CHECK(!DecodeItemIdentityParts(false, idRaw, true, 5u, &itemId,
                                   &itemCount));
    CHECK(!DecodeItemIdentityParts(true, 0u, true, 5u, &itemId,
                                   &itemCount));
    CHECK(!DecodeItemIdentityParts(true, idRaw, true, 5u, nullptr,
                                   &itemCount));
}

void TestOpenedState() {
    using namespace box_batch;
    CHECK(ResolveHasOpened(1, false, 0, false, 0));
    CHECK(ResolveHasOpened(0, true, 1, false, 0));
    CHECK(!ResolveHasOpened(0, true, 0, false, 0));
    CHECK(!ResolveHasOpened(0, false, 1, false, 0));
    CHECK(ResolveHasOpened(0, false, 0, true, 1));
    CHECK(!ResolveHasOpened(0, false, 0, true, 0));
    CHECK(!ResolveHasOpened(0, false, 0, false, 1));
}

void TestLootingMatch() {
    using namespace box_batch;
    const std::uint64_t players[4] = {5u, 9u, 7u, 9u};
    CHECK(MatchLootingPlayer(players, 4, 9u) == 9u);
    CHECK(MatchLootingPlayer(players, 4, 5u) == 5u);
    CHECK(MatchLootingPlayer(players, 4, 6u) == 0u);
    CHECK(MatchLootingPlayer(players, 4, 0u) == 0u);
    CHECK(MatchLootingPlayer(players, 0, 9u) == 0u);
    CHECK(MatchLootingPlayer(players, 100, 9u) == 0u);
    CHECK(MatchLootingPlayer(nullptr, 4, 9u) == 0u);

    // 整段失败后逐元素批读：失败元素归零，不影响其它元素命中
    std::uint64_t elems[4] = {5u, 9u, 7u, 9u};
    const bool elemOk[4] = {true, true, false, true};
    CHECK(MatchLootingPlayerWithFallback(elems, 4, false, elemOk, 0,
                                         9u) == 9u);
    CHECK(elems[2] == 0u && elems[1] == 9u);
    // fallbackStart 偏移索引正确
    const bool shiftedOk[6] = {false, false, true, true, false, true};
    std::uint64_t elems2[4] = {5u, 9u, 7u, 9u};
    CHECK(MatchLootingPlayerWithFallback(elems2, 4, false, shiftedOk, 2,
                                         9u) == 9u);
    // 整段成功时忽略逐元素结果
    std::uint64_t elems3[4] = {5u, 9u, 7u, 0u};
    const bool noneOk[4] = {false, false, false, false};
    CHECK(MatchLootingPlayerWithFallback(elems3, 4, true, noneOk, 0,
                                         9u) == 9u);
    // 没有可用逐元素结果时不命中
    std::uint64_t elems4[4] = {5u, 9u, 7u, 9u};
    CHECK(MatchLootingPlayerWithFallback(elems4, 4, false, nullptr, 0,
                                         9u) == 0u);
}

void TestGidValidationGate() {
    using namespace box_batch;
    const std::uint64_t rawRow = 0x10000000ULL;
    const std::uint64_t itemBase =
        rawRow + position_current::PickupItemInfoOffset;
    CHECK(NeedsGidValidation(rawRow, itemBase));
    CHECK(!NeedsGidValidation(rawRow, itemBase + 8u));
    CHECK(!NeedsGidValidation(0u, itemBase));
    CHECK(!NeedsGidValidation(rawRow + 1u, itemBase + 1u));
    CHECK(!NeedsGidValidation(0x800000000000ULL, itemBase));

    CHECK(pickup_batch::IsValidGidPair(true, 7u, 7u));
    CHECK(!pickup_batch::IsValidGidPair(true, 7u, 8u));
    CHECK(!pickup_batch::IsValidGidPair(true, 0u, 0u));
}

void TestRowMetadata() {
    using namespace box_batch;
    std::uint8_t span[kRowSpanLength]{};
    WriteU32(span, 4u);
    WriteU32(span + kRowPriceOffsetInSpan, 12345u);

    pickup_batch::RowMetadata meta{};
    CHECK(DecodeRowMetadata(span, &meta));
    CHECK(meta.quality == 4);
    CHECK(meta.price == 12345);

    WriteU32(span, 0u);
    CHECK(!DecodeRowMetadata(span, &meta));
    WriteU32(span, 7u);
    CHECK(!DecodeRowMetadata(span, &meta));
    WriteU32(span, 6u);
    WriteU32(span + kRowPriceOffsetInSpan, static_cast<std::uint32_t>(-1));
    CHECK(!DecodeRowMetadata(span, &meta));
    WriteU32(span + kRowPriceOffsetInSpan, 1000000000u);
    CHECK(DecodeRowMetadata(span, &meta));
    CHECK(!DecodeRowMetadata(nullptr, &meta));

    // 120B 整块失败后的 quality/price 窄读回退
    CHECK(ResolveRowMetadata(false, nullptr, true, true, 4, 12345, &meta));
    CHECK(meta.quality == 4 && meta.price == 12345);
    // 只有一侧窄读成功 -> 失败（旧校验器要求两个 Read 都成功）
    CHECK(!ResolveRowMetadata(false, nullptr, true, false, 4, 12345, &meta));
    CHECK(!ResolveRowMetadata(false, nullptr, false, true, 4, 12345, &meta));
    CHECK(!ResolveRowMetadata(false, nullptr, true, true, 0, 12345, &meta));
    CHECK(!ResolveRowMetadata(false, nullptr, true, true, 4, -1, &meta));
    // 整块成功但数值非法 -> 失败，不误用窄读缓冲
    std::uint8_t badSpan[kRowSpanLength]{};
    WriteU32(badSpan, 0u);
    WriteU32(badSpan + kRowPriceOffsetInSpan, 5u);
    CHECK(!ResolveRowMetadata(true, badSpan, true, true, 4, 12345, &meta));
    // 整块成功且合法 -> 用整块值
    CHECK(ResolveRowMetadata(true, span, true, true, 1, 1, &meta));
    CHECK(meta.quality == 6 && meta.price == 1000000000);
}

void TestProtectedRowCandidates() {
    using namespace box_batch;
    const std::uint64_t mask = pickup_batch::kProtectedPointerMask;
    const std::uint64_t plainRow = 0x12345000ULL;
    CHECK(TryPlaintextRowCandidate(0xFFFF12345000ULL));
    CHECK(!TryPlaintextRowCandidate(0u));
    CHECK(!TryPlaintextRowCandidate(0x12345001ULL));
    CHECK(!TryPlaintextRowCandidate(mask + 1ULL));

    const std::uint64_t key = 0xAA00000000ULL;
    CHECK(ProtectedDecodedCandidate(0xFFFF000000001234ULL, key) ==
          ((0x1234ULL ^ key) & mask));

    std::uint64_t candidate = 0;
    // 低 40 位是无效候选（未对齐）时解码候选命中
    const std::uint64_t unalignedRaw = 0x1234ULL;
    CHECK(TryDecodedRowCandidate(unalignedRaw, plainRow ^ 0x1234ULL,
                                 &candidate));
    CHECK(candidate == plainRow);
    // decoded == low 时不算解码候选
    CHECK(!TryDecodedRowCandidate(0x12345000ULL, 0u, &candidate));
    // 解码结果越界时拒绝
    CHECK(!TryDecodedRowCandidate(0x1234ULL, 0x1000ULL, &candidate));
    CHECK(!TryDecodedRowCandidate(0x1234ULL, 0x1234ULL, nullptr));
}

void TestRowCandidateSelection() {
    using namespace box_batch;
    std::uint8_t lowSpan[kRowSpanLength]{};
    std::uint8_t decodedSpan[kRowSpanLength]{};
    WriteU32(lowSpan, 3u);
    WriteU32(lowSpan + kRowPriceOffsetInSpan, 100u);
    WriteU32(decodedSpan, 5u);
    WriteU32(decodedSpan + kRowPriceOffsetInSpan, 200u);

    const RowCandidateResult lowOk = EvaluateRowCandidate(
        true, 0x10000000ULL, true, lowSpan, false, false, 0, 0);
    CHECK(lowOk.valid && lowOk.resolvedRow == 0x10000000ULL);
    CHECK(lowOk.metadata.quality == 3 && lowOk.metadata.price == 100);

    // 整块失败但窄读 quality/price 成功 -> 候选仍有效
    const RowCandidateResult lowParts = EvaluateRowCandidate(
        true, 0x10000000ULL, false, nullptr, true, true, 4, 55);
    CHECK(lowParts.valid && lowParts.resolvedRow == 0x10000000ULL);
    CHECK(lowParts.metadata.quality == 4 && lowParts.metadata.price == 55);

    // 整块成功但数值非法 -> 候选无效
    std::uint8_t badSpan[kRowSpanLength]{};
    WriteU32(badSpan, 0u);
    const RowCandidateResult bad = EvaluateRowCandidate(
        true, 0x10000000ULL, true, badSpan, true, true, 4, 55);
    CHECK(!bad.valid);

    // 未尝试/窄读缺一侧 -> 无效
    CHECK(!EvaluateRowCandidate(false, 0x10000000ULL, true, lowSpan, false,
                                false, 0, 0)
               .valid);
    CHECK(!EvaluateRowCandidate(true, 0x10000000ULL, false, nullptr, true,
                                false, 4, 55)
               .valid);

    const RowCandidateResult decodedOk = EvaluateRowCandidate(
        true, 0x20000000ULL, true, decodedSpan, false, false, 0, 0);
    const RowCandidateResult extraOk = EvaluateRowCandidate(
        true, 0x30000000ULL, true, decodedSpan, false, false, 0, 0);
    const RowCandidateResult invalid{};

    // 优先级：明文 > XOR 解码 > 延迟补读的 XOR 解码
    RowCandidateResult chosen =
        SelectRowCandidate(lowOk, decodedOk, extraOk);
    CHECK(chosen.valid && chosen.resolvedRow == 0x10000000ULL);
    chosen = SelectRowCandidate(invalid, decodedOk, extraOk);
    CHECK(chosen.valid && chosen.resolvedRow == 0x20000000ULL);
    chosen = SelectRowCandidate(invalid, invalid, extraOk);
    CHECK(chosen.valid && chosen.resolvedRow == 0x30000000ULL);
    chosen = SelectRowCandidate(invalid, invalid, invalid);
    CHECK(!chosen.valid && chosen.resolvedRow == 0u);
}

}  // namespace

int main() {
    TestCountBounds();
    TestSpanDecoding();
    TestItemIdentity();
    TestOpenedState();
    TestLootingMatch();
    TestGidValidationGate();
    TestRowMetadata();
    TestProtectedRowCandidates();
    TestRowCandidateSelection();
    if (g_failures != 0) {
        std::cerr << "BoxBatchTests: " << g_failures << " failures\n";
        return 1;
    }
    std::cout << "BoxBatchTests: all passed\n";
    return 0;
}
