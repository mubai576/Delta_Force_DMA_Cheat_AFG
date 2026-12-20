#pragma once
// 旧版 +317B900 坐标算术核心：Rol/Mix/DecodePair/DecodeFastInline。
// 调用关系：coord_decoder.hpp 的 DecodeFastInline() 与 coord_backend
// 复用这些内联函数。
#include <array>
#include <cstdint>
#include <cstring>

// Only the arithmetic of the supplied 2026-11-05 +317B900 dump.
// This is NOT a complete replacement for coordinate routing/key acquisition.
namespace coord_20261105 {
using Block = std::array<std::uint8_t, 16>;
inline std::uint64_t Rol64(std::uint64_t value, unsigned bits) {
  bits &= 63u;
  return bits ? (value << bits) | (value >> (64u - bits)) : value;
}
inline std::uint32_t Mix(std::uint32_t value) {
  return ((value << 4) ^ (value >> 5)) + value;
}
inline void DecodePair(std::uint8_t *bytes, std::uint64_t key) {
  std::uint32_t left, right;
  std::memcpy(&left, bytes, 4);
  std::memcpy(&right, bytes + 4, 4);
  std::uint32_t sum = 0x2E2AC13Au;
  for (unsigned round = 0; round < 10; ++round) {
    right -= Mix(left) ^
             (sum + static_cast<std::uint32_t>(Rol64(key, (sum >> 6) & 63u)));
    sum -= 0x9E3779B9u;
    left -=
        Mix(right) ^ (sum + static_cast<std::uint32_t>(Rol64(key, sum & 63u)));
  }
  std::memcpy(bytes, &left, 4);
  std::memcpy(bytes + 4, &right, 4);
}
// The assembly checks this tag extracted from the packed auxiliary value.
inline std::uint16_t SizeTag(std::uint16_t record08, std::uint64_t record18) {
  return static_cast<std::uint16_t>(
      ((std::uint64_t(record08) << 48) | record18) >> 48);
}
inline Block DecodeFastInline(Block input, std::uint64_t key,
                              std::uint16_t sizeTag, bool descriptorFlag04) {
  if (!descriptorFlag04)
    return input;  // +317B95B -> +317BE38
  DecodePair(input.data(), key);
  if (sizeTag == 0x10)
    DecodePair(input.data() + 8, key);  // +317BC35
  return input;
}
}  // namespace coord_20261105
