#pragma once
// 容器/死亡盒分层批读的纯规划与解析逻辑：不依赖 VMM/ATK/绘制层，
// 便于用独立测试固定指针校验、字段过滤、掠夺者匹配与行元数据的语义。

#include "../Game/Offsets.h"
#include "../Update/PickupBatch.h"

#include <cstdint>
#include <cstring>
#include <string>

namespace box_batch {

using pickup_batch::ProtectedDecodedCandidate;
using pickup_batch::RowCandidateResult;
using pickup_batch::SelectRowCandidate;
using pickup_batch::TryDecodedRowCandidate;

// 与既有 ReadEx 循环保持一致：count 必须满足 0 < count < 100。
inline constexpr std::int32_t kMaxLootingPlayers = 100;
inline constexpr std::int32_t kMaxContainerItems = 100;

inline bool ValidLootingCount(std::int32_t count) {
    return count > 0 && count < kMaxLootingPlayers;
}

inline bool ValidItemCount(std::int32_t count) {
    return count > 0 && count < kMaxContainerItems;
}

// TArray<*> 头部：data 指针 8 字节 + count 4 字节，一次 12 字节读取覆盖。
inline constexpr std::uint32_t kRepSpanLength = 12u;
// CurrentLootingPlayers (TArray<uint64_t>)：data 指针 + count + max，一次 16 字节读取覆盖。
inline constexpr std::uint32_t kLootSpanLength = 16u;

// 当前构建 InventoryItemInfo 的身份字段跨度：category(0x10)..count(0x3C)。
inline constexpr std::uint32_t kMetaSpanOffset = 0x10u;
inline constexpr std::uint32_t kMetaSpanLength = 0x3Cu - kMetaSpanOffset;
inline constexpr std::uint32_t kMetaIdOffset = 0x00u;
inline constexpr std::uint32_t kMetaGidOffset = 0x18u;
inline constexpr std::uint32_t kMetaCountOffset = 0x28u;

// DFMCommonItemRow 的校验跨度：quality(0x68)..price(0xDC)。
inline constexpr std::uint32_t kRowSpanOffset =
    position_current::ItemRowQualityOffset;
inline constexpr std::uint32_t kRowPriceOffsetInSpan =
    position_current::ItemRowInitialGuidePriceOffset -
    position_current::ItemRowQualityOffset;
inline constexpr std::uint32_t kRowSpanLength =
    kRowPriceOffsetInSpan + sizeof(std::int32_t);

static_assert(position_current::InventoryItemIdCategoryOffset ==
                  kMetaSpanOffset,
              "category offset changed without updating kMetaSpanOffset");
static_assert(position_current::InventoryItemIdSequenceOffset ==
                  kMetaSpanOffset + 4u,
              "sequence offset changed without updating kMetaIdOffset");
static_assert(position_current::InventoryItemGidOffset ==
                  kMetaSpanOffset + kMetaGidOffset,
              "gid offset changed without updating kMetaGidOffset");
static_assert(position_current::InventoryItemCountOffset ==
                  kMetaSpanOffset + kMetaCountOffset,
              "count offset changed without updating kMetaCountOffset");
static_assert(kRowSpanLength == 0x78u,
              "row quality/price span layout changed");

struct RepArraySpan {
    std::uint64_t data = 0;
    std::int32_t count = 0;
};

inline RepArraySpan DecodeRepArraySpan(const std::uint8_t* bytes) {
    RepArraySpan out{};
    if (!bytes) return out;
    std::memcpy(&out.data, bytes, sizeof(out.data));
    std::memcpy(&out.count, bytes + 8u, sizeof(out.count));
    return out;
}

// 整块 12B 读取失败时的窄读回退：指针与 count 各自独立成功，
// 失败字段按旧 ReadEx 语义归零。
inline RepArraySpan ResolveRepArraySpan(bool spanOk,
                                        const std::uint8_t* spanBytes,
                                        bool ptrOk, std::uint64_t ptr,
                                        bool countOk, std::int32_t count) {
    if (spanOk) return DecodeRepArraySpan(spanBytes);
    RepArraySpan out{};
    if (ptrOk) out.data = ptr;
    if (countOk) out.count = count;
    return out;
}

inline std::uint64_t DecodeLootingPointer(const std::uint8_t* bytes) {
    std::uint64_t ptr = 0;
    if (bytes) std::memcpy(&ptr, bytes, sizeof(ptr));
    return ptr;
}

inline std::int32_t DecodeLootingCount(const std::uint8_t* bytes) {
    std::int32_t count = 0;
    if (bytes) std::memcpy(&count, bytes + 8u, sizeof(count));
    return count;
}

// 整块 16B 读取失败时的窄读回退：指针与 count 各自独立成功，
// 失败字段按旧 ReadEx 语义归零。
inline RepArraySpan ResolveLootingSpan(bool spanOk,
                                       const std::uint8_t* spanBytes,
                                       bool ptrOk, std::uint64_t ptr,
                                       bool countOk, std::int32_t count) {
    if (spanOk) {
        RepArraySpan out{};
        out.data = DecodeLootingPointer(spanBytes);
        out.count = DecodeLootingCount(spanBytes);
        return out;
    }
    RepArraySpan out{};
    if (ptrOk) out.data = ptr;
    if (countOk) out.count = count;
    return out;
}

// 解析 InventoryItemInfo 身份跨度；category/sequence 无效时返回 false。
// 与 Pickup::UpItemRow 相同：category 取低 32 位，sequence 取高 32 位，
// 物品编号为 category * 10000 + sequence，count 为 0 时归一化为 1。
inline bool DecodeItemIdentityParts(bool idOk, std::uint64_t idRaw,
                                    bool countOk, std::uint32_t rawCount,
                                    std::string* itemId,
                                    std::uint32_t* itemCount) {
    if (!idOk || !itemId || !itemCount) return false;
    const std::uint32_t category =
        static_cast<std::uint32_t>(idRaw & 0xFFFFFFFFULL);
    const std::uint32_t sequence =
        static_cast<std::uint32_t>(idRaw >> 32);
    if (!pickup_batch::IsValidItemId(category, sequence)) return false;
    *itemId = std::to_string(pickup_batch::ComposeItemNumber(category, sequence));
    *itemCount = pickup_batch::NormalizeItemCount(countOk ? rawCount : 0u);
    return true;
}

inline bool DecodeItemIdentity(const std::uint8_t* metaSpan,
                               std::string* itemId,
                               std::uint32_t* itemCount) {
    if (!metaSpan || !itemId || !itemCount) return false;
    std::uint64_t idRaw = 0;
    std::uint32_t rawCount = 0;
    std::memcpy(&idRaw, metaSpan + kMetaIdOffset, sizeof(idRaw));
    std::memcpy(&rawCount, metaSpan + kMetaCountOffset, sizeof(rawCount));
    return DecodeItemIdentityParts(true, idRaw, true, rawCount, itemId,
                                   itemCount);
}

// 容器开启状态：bHasOpened 优先，未开启时用 bIsEmpty / bFinished 兜底。
inline bool ResolveHasOpened(std::uint8_t hasOpened,
                             bool isEmptyOk, std::uint8_t isEmpty,
                             bool finishedOk, std::uint8_t finished) {
    if (hasOpened != 0) return true;
    if (isEmptyOk && isEmpty != 0) return true;
    if (finishedOk && finished != 0) return true;
    return false;
}

// 匹配上次掠夺者：全部元素中最后一个与 lastOwnerUin 相等的值，未命中返回 0。
inline std::uint64_t MatchLootingPlayer(const std::uint64_t* players,
                                        std::int32_t count,
                                        std::uint64_t lastOwnerUin) {
    if (!players || lastOwnerUin == 0 || !ValidLootingCount(count)) return 0;
    std::uint64_t match = 0;
    for (std::int32_t i = 0; i < count; ++i) {
        if (players[i] == lastOwnerUin) match = players[i];
    }
    return match;
}

// 掠夺者数组整段读取失败后使用逐元素批读结果：失败元素按旧 ReadEx 语义
// 归零后再匹配（lastOwnerUin 非零，归零元素不会命中）。
inline std::uint64_t MatchLootingPlayerWithFallback(
    std::uint64_t* players, std::int32_t count, bool segmentOk,
    const bool* elementFallbackOk, std::int32_t fallbackStart,
    std::uint64_t lastOwnerUin) {
    if (!players || lastOwnerUin == 0 || !ValidLootingCount(count)) return 0;
    if (!segmentOk) {
        if (!elementFallbackOk) return 0;
        for (std::int32_t i = 0; i < count; ++i) {
            if (!elementFallbackOk[fallbackStart + i]) players[i] = 0;
        }
    }
    return MatchLootingPlayer(players, count, lastOwnerUin);
}

// 与 mem::IsValidPointer 相同的对象指针判定（GID 校验分支使用同一条件）。
inline bool IsValidObjectPointer(std::uint64_t ptr) {
    return !(ptr < 0x1000000ULL || ptr > 0x7FFFFFF00000ULL ||
             (ptr % sizeof(std::uint64_t)) != 0ULL);
}

inline bool NeedsGidValidation(std::uint64_t rawRow, std::uint64_t itemBase) {
    return IsValidObjectPointer(rawRow) &&
           itemBase == rawRow + position_current::PickupItemInfoOffset;
}

// 解析批读得到的 DFMCommonItemRow 校验跨度（quality/price 必须同时在合法区间）。
inline bool DecodeRowMetadata(const std::uint8_t* rowSpan,
                              pickup_batch::RowMetadata* out) {
    if (!rowSpan || !out) return false;
    std::int32_t quality = 0;
    std::int32_t price = 0;
    std::memcpy(&quality, rowSpan, sizeof(quality));
    std::memcpy(&price, rowSpan + kRowPriceOffsetInSpan, sizeof(price));
    return pickup_batch::AcceptRowMetadata(true, true, quality, price, out);
}

// row 120B 校验跨度失败时的窄读回退：quality/price 分别批读，两者都成功
// 且在合法区间才通过（与旧校验器两个 Read 都成功才返回 true 一致）。
// 整块读取成功时直接以整块结果为准，不再看窄读缓冲（避免误用零值）。
inline bool ResolveRowMetadata(bool spanReadOk, const std::uint8_t* rowSpan,
                               bool qualityReadOk, bool priceReadOk,
                               std::int32_t quality, std::int32_t price,
                               pickup_batch::RowMetadata* out) {
    if (spanReadOk) return DecodeRowMetadata(rowSpan, out);
    return pickup_batch::AcceptRowMetadata(qualityReadOk, priceReadOk,
                                           quality, price, out);
}

inline bool TryPlaintextRowCandidate(std::uint64_t raw) {
    return pickup_batch::CanTryPlaintextPointer(raw);
}

inline RowCandidateResult EvaluateRowCandidate(
    bool tried, std::uint64_t candidate, bool spanReadOk,
    const std::uint8_t* rowSpan, bool qualityReadOk, bool priceReadOk,
    std::int32_t quality, std::int32_t price) {
    RowCandidateResult result{};
    if (!tried) return result;
    pickup_batch::RowMetadata meta{};
    if (!ResolveRowMetadata(spanReadOk, rowSpan, qualityReadOk, priceReadOk,
                            quality, price, &meta))
        return result;
    result.valid = true;
    result.resolvedRow = candidate;
    result.metadata = meta;
    return result;
}

}  // namespace box_batch
