#pragma once
// Signature-assisted ACE shadow layout discovery.
//
// The hardcoded offsets in Game/Offsets.h remain the fast path.  When a
// game update moves the callback/context block, AES table, category map or
// encoded manager field, ShadowContext::Init() falls back to this scanner:
//   - region base is derived from the callback slot pointer using the 64 KiB
//     allocation granularity of the ACE anonymous region;
//   - the self pointer is found by scanning a 1 MiB window for a qword equal
//     to the candidate region base, validated by its layer mode bytes;
//   - the AES constant table is located by its stable 32-byte prefix;
//   - Path1Disabled/FlsIndex are found immediately before the AES table;
//   - the category slot map is located by its 59-qword slot-index structure;
//   - EncodedManager is located by trying qwords near the self pointer with
//     the current DeobfManager decoder and requiring an aligned pointer.
//
// This only covers layout movement.  If the per-build crypto formulas or the
// slot transforms themselves change, those still require a new lift/table
// update (the scanner cannot synthesize new arithmetic).
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#include "../../Game/Offsets.h"
#include "types.hpp"

// ACE shadow 布局扫描：固定偏移失效时，通过回调槽、稳定字节签名和槽位表结构
// 重新定位匿名区域内的字段；只处理布局漂移，不推导新增的加密算法。
namespace position_shadow {

struct ShadowLayout {
  Address callback_entry_offset = CallbackEntryOffset;
  Address path1_disabled_offset = Path1DisabledOffset;
  Address fls_index_offset = FlsIndexOffset;
  Address aes_constants_offset = AesConstantsOffset;
  Address path1_context_offset = Path1ContextOffset;
  Address anchor_thread_handle_offset = AnchorThreadHandleOffset;
  Address aes_enable_offset = AesEnableOffset;
  Address ymm15_ram_ptr_offset = Ymm15RamPtrOffset;
  Address ymm15_mac_tag_offset = Ymm15MacTagOffset;
  Address self_base_offset = SelfBaseOffset;
  Address layer1_mode_offset = Layer1ModeOffset;
  Address layer2_mode_offset = Layer2ModeOffset;
  Address encoded_manager_offset = EncodedManagerOffset;
  Address category_slot_map_offset = CategorySlotMapOffset;
  bool from_signature = false;
};

namespace layout_scan {

constexpr Address kScanWindowStart = 0x80000ULL;
constexpr std::size_t kScanWindowSize = 0x100000ULL;

// First 32 bytes of the ACE AES constant table (identical in the 2026-12-20
// and 2026-12-23 layouts; unique inside the region window in both dumps).
constexpr std::array<std::uint8_t, 32> kAesPrefix = {
    0xE0, 0xAC, 0xCE, 0xEA, 0xAC, 0xCE, 0xEA, 0xAC,
    0xE1, 0xAC, 0xCE, 0xEA, 0xAC, 0xCE, 0xEA, 0xAC,
    0x08, 0xC9, 0xBC, 0xF3, 0x67, 0xE6, 0x09, 0x6A,
    0x3B, 0xA7, 0xCA, 0x84, 0x85, 0xAE, 0x67, 0xBB};

constexpr std::int64_t kPath1ContextRel =
    static_cast<std::int64_t>(Path1ContextOffset) -
    static_cast<std::int64_t>(SelfBaseOffset);
constexpr std::int64_t kAnchorHandleRel =
    static_cast<std::int64_t>(AnchorThreadHandleOffset) -
    static_cast<std::int64_t>(SelfBaseOffset);
constexpr std::int64_t kAesEnableRel =
    static_cast<std::int64_t>(AesEnableOffset) -
    static_cast<std::int64_t>(SelfBaseOffset);
constexpr std::int64_t kYmm15RamPtrRel =
    static_cast<std::int64_t>(Ymm15RamPtrOffset) -
    static_cast<std::int64_t>(SelfBaseOffset);
constexpr std::int64_t kYmm15MacTagRel =
    static_cast<std::int64_t>(Ymm15MacTagOffset) -
    static_cast<std::int64_t>(SelfBaseOffset);
constexpr std::int64_t kLayer1ModeRel =
    static_cast<std::int64_t>(Layer1ModeOffset) -
    static_cast<std::int64_t>(SelfBaseOffset);
constexpr std::int64_t kLayer2ModeRel =
    static_cast<std::int64_t>(Layer2ModeOffset) -
    static_cast<std::int64_t>(SelfBaseOffset);

inline std::uint32_t Load32(const std::uint8_t *p) noexcept {
  std::uint32_t v = 0;
  std::memcpy(&v, p, sizeof(v));
  return v;
}

inline std::uint64_t Load64(const std::uint8_t *p) noexcept {
  std::uint64_t v = 0;
  std::memcpy(&v, p, sizeof(v));
  return v;
}

inline Address AddSigned(Address base, std::int64_t delta) noexcept {
  if (delta < 0) {
    const auto d = static_cast<Address>(-delta);
    return base >= d ? base - d : 0;
  }
  return base + static_cast<Address>(delta);
}

inline bool ReadWindow(const dfposition::Reader &reader, Address anon_base,
                       std::vector<std::uint8_t> &out) {
  out.assign(kScanWindowSize, 0);
  const Address start = anon_base + kScanWindowStart;
  constexpr std::size_t kChunk = 0x10000u;
  for (std::size_t off = 0; off < kScanWindowSize; off += kChunk) {
    const std::size_t n = (std::min)(kChunk, kScanWindowSize - off);
    if (reader(start + off, out.data() + off, n))
      continue;
    // Some readers reject large cross-page blocks; retry this chunk by pages.
    for (std::size_t p = 0; p < n; p += 0x1000u) {
      const std::size_t pn = (std::min)(std::size_t{0x1000u}, n - p);
      if (!reader(start + off + p, out.data() + off + p, pn))
        return false;
    }
  }
  return true;
}

inline bool SelfBlockLooksValid(const std::vector<std::uint8_t> &buf,
                                std::size_t self_index,
                                Address expected_base) noexcept {
  if (self_index < 0x80u || self_index + 0x60u > buf.size())
    return false;
  if (Load64(buf.data() + self_index) != expected_base)
    return false;
  if (buf[self_index + 0x50u] > 1u || buf[self_index + 0x51u] > 1u)
    return false;
  return Load32(buf.data() + self_index - 0x20u) <= 1u;
}

inline bool IsCategorySlotMap(const std::uint8_t *p) noexcept {
  std::uint64_t seen_mask = 0;
  std::uint32_t nonzero = 0;
  std::uint64_t max_value = 0;
  for (std::size_t i = 0; i < CategoryCount; ++i) {
    const std::uint64_t v = Load64(p + i * 8u);
    if (v > 0x3Fu)
      return false;
    if (v != 0) {
      ++nonzero;
      seen_mask |= 1ULL << v;
    }
    if (v > max_value)
      max_value = v;
  }
  if (nonzero < 40u)
    return false;
  // The map entry for the lowest category is the default/pass-through slot,
  // which is also the highest slot index in the table.  Requiring the first
  // qword to be the maximum keeps a shifted window over a run of small values
  // from being mistaken for the real map start.
  if (Load64(p) != max_value)
    return false;
  std::uint32_t distinct = 0;
  while (seen_mask) {
    seen_mask &= seen_mask - 1u;
    ++distinct;
  }
  return distinct >= 20u;
}

template <class ManagerDecoder>
bool ValidateLayout(const dfposition::Reader &reader, Address anon_base,
                    const ShadowLayout &layout, ManagerDecoder &&decode) {
  Address self = 0;
  std::uint8_t l1 = 0, l2 = 0;
  std::uint32_t aes_enable = 0;
  std::array<std::uint8_t, kAesPrefix.size()> aes_prefix{};
  std::array<std::uint64_t, CategoryCount> category_map{};
  std::uint64_t encoded_manager = 0;
  if (!reader(anon_base + layout.self_base_offset, &self, sizeof(self)) ||
      self != anon_base ||
      !reader(anon_base + layout.layer1_mode_offset, &l1, sizeof(l1)) ||
      l1 > 1u ||
      !reader(anon_base + layout.layer2_mode_offset, &l2, sizeof(l2)) ||
      l2 > 1u ||
      !reader(anon_base + layout.aes_enable_offset, &aes_enable,
              sizeof(aes_enable)) ||
      aes_enable > 1u ||
      !reader(anon_base + layout.aes_constants_offset, aes_prefix.data(),
              aes_prefix.size()) ||
      aes_prefix != kAesPrefix ||
      !reader(anon_base + layout.category_slot_map_offset, category_map.data(),
              sizeof(category_map))) {
    return false;
  }
  for (const std::uint64_t v : category_map) {
    if (v > 0x3Fu)
      return false;
  }
  if (!reader(anon_base + layout.encoded_manager_offset, &encoded_manager,
              sizeof(encoded_manager)))
    return false;
  const std::uint64_t manager = decode(encoded_manager, l2 == 1u);
  return manager >= 0x10000ULL && manager <= 0x7FFFFFFFFFFFULL &&
         (manager & 0xFFFULL) == 0;
}

template <class ManagerDecoder>
bool ResolveBySignature(const dfposition::Reader &reader, Address base,
                        Address callback_entry, ManagerDecoder &&decode,
                        ShadowLayout &out_layout, Address &out_anon_base) {
  if (!base || !callback_entry)
    return false;
  const Address page = callback_entry & ~0xFFFFULL;
  // Both known layouts have callback_entry_offset ~0x69xxx, i.e. the
  // callback lives in the 7th 64 KiB page of the allocation.  Try that first,
  // then nearby pages.
  static constexpr int kPageOrder[] = {6, 5, 7, 4, 8, 3, 9, 2, 10, 1, 11,
                                       0, 12, 13, 14, 15, 16, 17, 18, 19, 20};
  std::vector<std::uint8_t> buf;
  for (const int pages_back : kPageOrder) {
    const Address back = static_cast<Address>(pages_back) * 0x10000ULL;
    if (page < back)
      continue;
    const Address candidate = page - back;
    if (!candidate || candidate > 0x7FFFFFFFFFFFULL)
      continue;
    if (!ReadWindow(reader, candidate, buf))
      continue;

    std::size_t self_index = buf.size();
    Address self_offset = 0;
    for (std::size_t off = 0; off + 8u <= buf.size(); off += 8u) {
      if (Load64(buf.data() + off) != candidate)
        continue;
      if (!SelfBlockLooksValid(buf, off, candidate))
        continue;
      self_index = off;
      self_offset = kScanWindowStart + static_cast<Address>(off);
      break;
    }
    if (self_index == buf.size())
      continue;

    std::size_t aes_index = buf.size();
    Address path1_disabled_offset = 0;
    Address fls_index_offset = 0;
    for (std::size_t i = 0; i + kAesPrefix.size() <= buf.size(); ++i) {
      if (std::memcmp(buf.data() + i, kAesPrefix.data(), kAesPrefix.size()) !=
          0)
        continue;
      const Address aes_offset = kScanWindowStart + static_cast<Address>(i);
      bool found_fls = false;
      for (std::uint64_t delta = 4; delta <= 0x40u; delta += 4u) {
        if (aes_offset < kScanWindowStart + delta)
          break;
        const std::size_t p =
            static_cast<std::size_t>(aes_offset - kScanWindowStart - delta);
        if (p + 8u > buf.size())
          continue;
        if (Load32(buf.data() + p) != 0xFFFFFFFFu)
          continue;
        const std::uint32_t fls = Load32(buf.data() + p + 4u);
        if (fls > 0xFFFFu)
          continue;
        path1_disabled_offset = aes_offset - delta;
        fls_index_offset = path1_disabled_offset + 4u;
        found_fls = true;
        break;
      }
      if (found_fls) {
        aes_index = i;
        break;
      }
    }
    if (aes_index == buf.size())
      continue;

    std::size_t category_index = buf.size();
    for (std::size_t off = 0; off + CategoryCount * 8u <= buf.size();
         off += 8u) {
      if (IsCategorySlotMap(buf.data() + off)) {
        category_index = off;
        break;
      }
    }
    if (category_index == buf.size())
      continue;

    bool manager_found = false;
    Address encoded_manager_offset = 0;
    const bool mode1 = buf[self_index + 0x51u] == 1u;
    for (std::int64_t rel = -0x400; rel <= 0x1000 && !manager_found;
         rel += 8) {
      const std::int64_t idx = static_cast<std::int64_t>(self_index) + rel;
      if (idx < 0 ||
          static_cast<std::size_t>(idx) + 8u > buf.size())
        continue;
      const std::uint64_t enc = Load64(buf.data() + idx);
      const std::uint64_t manager = decode(enc, mode1);
      if (manager < 0x10000ULL || manager > 0x7FFFFFFFFFFFULL ||
          (manager & 0xFFFULL) != 0)
        continue;
      encoded_manager_offset =
          kScanWindowStart + static_cast<Address>(idx);
      manager_found = true;
    }
    if (!manager_found)
      continue;

    ShadowLayout layout;
    layout.callback_entry_offset = callback_entry - candidate;
    layout.self_base_offset = self_offset;
    layout.path1_context_offset =
        AddSigned(self_offset, kPath1ContextRel);
    layout.anchor_thread_handle_offset =
        AddSigned(self_offset, kAnchorHandleRel);
    layout.aes_enable_offset = AddSigned(self_offset, kAesEnableRel);
    layout.ymm15_ram_ptr_offset = AddSigned(self_offset, kYmm15RamPtrRel);
    layout.ymm15_mac_tag_offset = AddSigned(self_offset, kYmm15MacTagRel);
    layout.layer1_mode_offset = AddSigned(self_offset, kLayer1ModeRel);
    layout.layer2_mode_offset = AddSigned(self_offset, kLayer2ModeRel);
    layout.aes_constants_offset =
        kScanWindowStart + static_cast<Address>(aes_index);
    layout.path1_disabled_offset = path1_disabled_offset;
    layout.fls_index_offset = fls_index_offset;
    layout.category_slot_map_offset =
        kScanWindowStart + static_cast<Address>(category_index);
    layout.encoded_manager_offset = encoded_manager_offset;
    layout.from_signature = true;
    if (!ValidateLayout(reader, candidate, layout, decode))
      continue;
    out_layout = layout;
    out_anon_base = candidate;
    return true;
  }
  return false;
}

}  // namespace layout_scan

}  // namespace position_shadow
