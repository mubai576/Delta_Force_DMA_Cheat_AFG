#pragma once
// 骨骼/武器离散批读的纯规划与校验辅助：不依赖 VMM/ATK 运行库，便于测试。
#include "../Memory/AtkChainWire.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace bone_batch {

inline constexpr std::uint64_t kUserPointerMask = 0xFFFFFFFFFFULL;
// CachedBoneSpaceTransforms 实测 Num=75，BoneID 含索引 64（右脚跟），
// 因此至少读取 65 项（0xC30）才能覆盖全部取用骨点。
inline constexpr std::uint32_t kBoneCount = 65u;
inline constexpr std::uint32_t kBoneTransformBytes = 0x30u;
inline constexpr std::uint32_t kBoneBlockBytes =
    kBoneCount * kBoneTransformBytes;  // 0xC30
inline constexpr std::uint32_t kWeaponBlockLimit = 1024u;
inline constexpr std::uint64_t kMinimumUserAddress = 0x10000ULL;
inline constexpr std::uint64_t kMaximumUserAddress = 0x7FFFFFFFFFFFULL;

struct WeaponBlockLayout {
    bool valid = false;
    std::uint64_t base = 0;
    std::uint32_t size = 0;
};

inline bool IsPlausibleUserAddress(std::uint64_t address) {
    return address >= kMinimumUserAddress && address <= kMaximumUserAddress;
}

inline WeaponBlockLayout ResolveWeaponBlockLayout(
    std::uint64_t weaponIdOffset,
    std::uint64_t weaponPartNodesOffset,
    std::uint64_t currentModularWeaponDescOffset,
    std::uint32_t maxSpan = kWeaponBlockLimit) {
    if (!weaponIdOffset || !weaponPartNodesOffset ||
        !currentModularWeaponDescOffset) {
        return {};
    }
    std::uint64_t low = weaponIdOffset;
    if (weaponPartNodesOffset < low) low = weaponPartNodesOffset;
    if (currentModularWeaponDescOffset < low) low = currentModularWeaponDescOffset;
    std::uint64_t high = weaponIdOffset;
    if (weaponPartNodesOffset > high) high = weaponPartNodesOffset;
    if (currentModularWeaponDescOffset > high) high = currentModularWeaponDescOffset;
    if (high > UINT64_MAX - sizeof(std::uint64_t)) return {};
    high += sizeof(std::uint64_t);
    const std::uint64_t span = high - low;
    if (span == 0u || span > maxSpan) return {};
    WeaponBlockLayout layout;
    layout.valid = true;
    layout.base = low;
    layout.size = static_cast<std::uint32_t>(span);
    return layout;
}

inline std::uint64_t MaskUserPointer(std::uint64_t value) {
    return value & kUserPointerMask;
}

inline bool IsValidUserPointer(std::uint64_t pointer) {
    return !(pointer < 0x1000000ULL || pointer > 0x7FFFFFF00000ULL ||
             (pointer % sizeof(std::uint64_t)) != 0u);
}

inline std::uint64_t MaskPointerAfterRead(bool readOk, std::uint64_t raw) {
    if (!readOk) return 0u;
    const std::uint64_t masked = MaskUserPointer(raw);
    return IsPlausibleUserAddress(masked) ? masked : 0u;
}

inline bool AcceptResolvedPointer(bool readOk, std::uint64_t raw,
                                  std::uint64_t* out) {
    if (!readOk || !out) return false;
    const std::uint64_t masked = MaskUserPointer(raw);
    if (!IsValidUserPointer(masked)) return false;
    *out = masked;
    return true;
}

inline bool BuildDirectReadItem(std::uint64_t address, void* output,
                                std::uint32_t length,
                                atk_chain::Item* item) {
    if (!item || !IsPlausibleUserAddress(address) || !output || length == 0u ||
        length > atk_chain::kMaxFinalBytes) {
        return false;
    }
    *item = atk_chain::Item{};
    item->baseAddress = address;
    item->flags = atk_chain::kFlagVirtual;
    item->hopCount = 0u;
    item->finalOffset = 0;
    item->finalLength = length;
    item->outputBuffer = output;
    return atk_chain::IsValidItem(*item);
}

inline bool ItemCompleted(bool transportOk, const atk_chain::Item& item,
                          const atk_chain::Result& result) {
    return transportOk && result.status == atk_chain::kStatusOk &&
           result.bytesRead == item.finalLength;
}

inline bool ExtractWeaponBlockFields(const std::uint8_t* block,
                                     std::uint32_t blockBytes,
                                     const WeaponBlockLayout& layout,
                                     std::uint64_t weaponIdOffset,
                                     std::uint64_t weaponPartNodesOffset,
                                     std::uint64_t descOffset,
                                     std::uint64_t* weaponID,
                                     std::uint64_t* weaponPartNodes,
                                     std::uint64_t* currentWeaponDesc) {
    if (!block || !layout.valid || blockBytes < layout.size ||
        !weaponID || !weaponPartNodes || !currentWeaponDesc) {
        return false;
    }
    const auto field = [&](std::uint64_t offset, void* dst, std::size_t size) {
        if (offset < layout.base || offset - layout.base > layout.size ||
            size > layout.size - (offset - layout.base)) {
            return false;
        }
        std::memcpy(dst, block + (offset - layout.base), size);
        return true;
    };
    std::uint64_t id = 0, nodes = 0, desc = 0;
    if (!field(weaponIdOffset, &id, sizeof(id)) ||
        !field(weaponPartNodesOffset, &nodes, sizeof(nodes)) ||
        !field(descOffset, &desc, sizeof(desc))) {
        return false;
    }
    *weaponID = id;
    *weaponPartNodes = MaskUserPointer(nodes);
    *currentWeaponDesc = MaskUserPointer(desc);
    return true;
}

// 分字段跟踪武器读取成功状态：布局降级、连续块失败后的窄读以及 VMM
// 回退都只采用真正读成功的字段，避免用零覆盖未读成功的旧值。
struct WeaponFields {
    bool weaponIDLoaded = false;
    std::uint64_t weaponID = 0;
    bool weaponPartNodesLoaded = false;
    std::uint64_t weaponPartNodes = 0;
    bool currentWeaponDescLoaded = false;
    std::uint64_t currentWeaponDesc = 0;

    bool AnyLoaded() const {
        return weaponIDLoaded || weaponPartNodesLoaded ||
               currentWeaponDescLoaded;
    }

    void ApplyWeaponID(bool ok, std::uint64_t value) {
        if (!ok) return;
        weaponIDLoaded = true;
        weaponID = value;
    }

    void ApplyWeaponPartNodes(bool ok, std::uint64_t value) {
        if (!ok) return;
        weaponPartNodesLoaded = true;
        weaponPartNodes = MaskUserPointer(value);
    }

    void ApplyCurrentWeaponDesc(bool ok, std::uint64_t value) {
        if (!ok) return;
        currentWeaponDescLoaded = true;
        currentWeaponDesc = MaskUserPointer(value);
    }
};

inline bool ApplyWeaponBlockFields(WeaponFields* fields,
                                   const std::uint8_t* block,
                                   std::uint32_t blockBytes,
                                   const WeaponBlockLayout& layout,
                                   std::uint64_t weaponIdOffset,
                                   std::uint64_t weaponPartNodesOffset,
                                   std::uint64_t descOffset) {
    if (!fields) return false;
    std::uint64_t id = 0, nodes = 0, desc = 0;
    if (!ExtractWeaponBlockFields(block, blockBytes, layout, weaponIdOffset,
                                  weaponPartNodesOffset, descOffset, &id,
                                  &nodes, &desc)) {
        return false;
    }
    fields->ApplyWeaponID(true, id);
    fields->ApplyWeaponPartNodes(true, nodes);
    fields->ApplyCurrentWeaponDesc(true, desc);
    return true;
}

inline bool ShouldReadNodeWeaponId(std::uint64_t maskedWeaponPartNodes) {
    return maskedWeaponPartNodes != 0u;
}

inline bool ShouldReadDescWeaponId(std::uint64_t weaponID,
                                   std::uint64_t maskedDesc) {
    return weaponID == 0u && maskedDesc != 0u;
}

inline std::uint64_t ResolveWeaponId(std::uint64_t weaponID, bool nodeLoaded,
                                     std::uint64_t nodeWeaponID, bool descLoaded,
                                     std::uint64_t descWeaponID) {
    if (nodeLoaded && nodeWeaponID != 0u) return nodeWeaponID;
    if (weaponID != 0u) return weaponID;
    if (descLoaded) return descWeaponID;
    return weaponID;
}

}  // namespace bone_batch
