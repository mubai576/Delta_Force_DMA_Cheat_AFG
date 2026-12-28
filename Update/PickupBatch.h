#pragma once
// 拾取物字段批读的纯校验逻辑：不依赖 VMM/ATK，便于独立测试。

#include <cstdint>

namespace pickup_batch {

inline constexpr std::uint64_t kProtectedPointerMask = 0xFFFFFFFFFFULL;
inline constexpr std::uint64_t kMinimumProtectedAddress = 0x10000ULL;
inline constexpr std::uint64_t kMaximumProtectedAddress = 0x7FFFFFFFFFFFULL;
inline constexpr std::uint32_t kMaximumItemSequence = 10000u;
inline constexpr std::int32_t kMinimumQuality = 1;
inline constexpr std::int32_t kMaximumQuality = 6;
inline constexpr std::int32_t kMinimumPrice = 0;
inline constexpr std::int32_t kMaximumPrice = 1000000000;

struct RowMetadata {
    std::int32_t quality = 0;
    std::int32_t price = 0;
};

inline bool IsValidItemId(std::uint32_t category, std::uint32_t sequence) {
    return category != 0u && sequence < kMaximumItemSequence;
}

inline std::uint64_t ComposeItemNumber(std::uint32_t category,
                                       std::uint32_t sequence) {
    return static_cast<std::uint64_t>(category) * kMaximumItemSequence +
           sequence;
}

inline std::uint32_t NormalizeItemCount(std::uint32_t itemCount) {
    return itemCount == 0u ? 1u : itemCount;
}

inline bool IsValidGidPair(bool validate, std::uint64_t inventoryGid,
                           std::uint64_t itemGid) {
    return !validate ||
           (inventoryGid != 0u && itemGid != 0u && itemGid == inventoryGid);
}

inline bool IsValidRowMetadata(std::int32_t quality, std::int32_t price) {
    return quality >= kMinimumQuality && quality <= kMaximumQuality &&
           price >= kMinimumPrice && price <= kMaximumPrice;
}

inline bool AcceptRowMetadata(bool qualityReadOk, bool priceReadOk,
                              std::int32_t quality, std::int32_t price,
                              RowMetadata* metadata) {
    if (!metadata || !qualityReadOk || !priceReadOk ||
        !IsValidRowMetadata(quality, price)) {
        return false;
    }
    metadata->quality = quality;
    metadata->price = price;
    return true;
}

inline std::uint64_t PlaintextPointer(std::uint64_t raw) {
    return raw & kProtectedPointerMask;
}

inline bool CanTryPlaintextPointer(std::uint64_t raw) {
    const std::uint64_t low = PlaintextPointer(raw);
    return low >= kMinimumProtectedAddress &&
           low <= kMaximumProtectedAddress && (low & 7u) == 0u;
}

// 受保护指针候选：明文候选与 XOR 解码候选。两者校验规则与
// GamePositions::ResolveProtectedPointer 一致：先明文，再 XOR 解码。
inline std::uint64_t ProtectedDecodedCandidate(std::uint64_t raw,
                                               std::uint64_t key) {
    return ((raw & kProtectedPointerMask) ^ key) & kProtectedPointerMask;
}

inline bool TryDecodedRowCandidate(std::uint64_t raw, std::uint64_t key,
                                   std::uint64_t* candidate) {
    if (!candidate) return false;
    const std::uint64_t low = PlaintextPointer(raw);
    const std::uint64_t decoded = ProtectedDecodedCandidate(raw, key);
    if (decoded == low || !CanTryPlaintextPointer(decoded)) return false;
    *candidate = decoded;
    return true;
}

struct RowCandidateResult {
    bool valid = false;
    std::uint64_t resolvedRow = 0;
    RowMetadata metadata{};
};

inline RowCandidateResult EvaluateRowColumns(
    bool tried, std::uint64_t candidate, bool qualityReadOk,
    bool priceReadOk, std::int32_t quality, std::int32_t price) {
    RowCandidateResult result{};
    if (!tried) return result;
    RowMetadata metadata{};
    if (!AcceptRowMetadata(qualityReadOk, priceReadOk, quality, price,
                           &metadata)) {
        return result;
    }
    result.valid = true;
    result.resolvedRow = candidate;
    result.metadata = metadata;
    return result;
}

inline RowCandidateResult SelectRowCandidate(
    const RowCandidateResult& low, const RowCandidateResult& decoded,
    const RowCandidateResult& decodedExtra) {
    if (low.valid) return low;
    if (decoded.valid) return decoded;
    return decodedExtra;
}

}  // namespace pickup_batch
