#pragma once
// Pure helpers for mapping mem::ReadSpec batches onto ATK virtual direct reads.
// Kept independent from VMM/LeechCore so the mapping and result semantics can
// be covered by standalone unit tests.

#include "AtkChainWire.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace mem_batch {

enum class MapResult {
  Ready,
  NoReadableSpecs,
  NeedsVmmFallback,
};

template <typename Spec>
inline MapResult BuildDirectItems(const Spec* specs, std::size_t count,
                                  std::vector<atk_chain::Item>* items,
                                  std::vector<std::size_t>* specIndices) {
  if (!items || !specIndices) return MapResult::NeedsVmmFallback;
  items->clear();
  specIndices->clear();
  if (!specs || count == 0u) return MapResult::NoReadableSpecs;
  items->reserve(count);
  specIndices->reserve(count);

  bool anyReadable = false;
  for (std::size_t i = 0u; i < count; ++i) {
    const Spec& spec = specs[i];
    if (!spec.addr || !spec.buf || !spec.size) continue;
    anyReadable = true;
    if (spec.size > atk_chain::kMaxFinalBytes) {
      items->clear();
      specIndices->clear();
      return MapResult::NeedsVmmFallback;
    }

    atk_chain::Item item{};
    item.baseAddress = spec.addr;
    item.flags = atk_chain::kFlagVirtual;
    item.hopCount = 0u;
    item.finalOffset = 0;
    item.finalLength = static_cast<std::uint32_t>(spec.size);
    item.outputBuffer = spec.buf;
    if (!atk_chain::IsValidItem(item)) {
      items->clear();
      specIndices->clear();
      return MapResult::NeedsVmmFallback;
    }
    items->push_back(item);
    specIndices->push_back(i);
  }
  return anyReadable ? MapResult::Ready : MapResult::NoReadableSpecs;
}

// Applies per-item results after a successful ATK transport. Skipped specs
// keep ok=false and their buffers untouched, matching the VMM scatter path.
// Failed valid specs are zero-filled, matching ZEROPAD_ON_FAIL semantics.
template <typename Spec>
inline bool ApplyDirectResults(
    const Spec* specs, std::size_t specCount,
    const std::vector<std::size_t>& specIndices,
    const std::vector<atk_chain::Item>& items,
    const std::vector<atk_chain::Result>& results, bool* ok) {
  if (!specs || specIndices.size() != items.size() ||
      results.size() != items.size()) {
    return false;
  }

  for (std::size_t itemIndex = 0u; itemIndex < items.size(); ++itemIndex) {
    const std::size_t specIndex = specIndices[itemIndex];
    if (specIndex >= specCount) return false;
    for (std::size_t previous = 0u; previous < itemIndex; ++previous) {
      if (specIndices[previous] == specIndex) return false;
    }

    const Spec& spec = specs[specIndex];
    const atk_chain::Item& item = items[itemIndex];
    if (!spec.addr || !spec.buf || spec.size == 0u ||
        item.finalLength != spec.size || item.outputBuffer != spec.buf) {
      return false;
    }
  }

  bool allOk = true;
  for (std::size_t itemIndex = 0u; itemIndex < items.size(); ++itemIndex) {
    const std::size_t specIndex = specIndices[itemIndex];
    const Spec& spec = specs[specIndex];
    const atk_chain::Item& item = items[itemIndex];
    const atk_chain::Result& result = results[itemIndex];
    const bool itemOk =
        result.status == atk_chain::kStatusOk &&
        result.bytesRead == item.finalLength;
    if (!itemOk) {
      std::memset(spec.buf, 0, spec.size);
    }
    if (ok) ok[specIndex] = itemOk;
    allOk = allOk && itemOk;
  }
  return allOk;
}

}  // namespace mem_batch
