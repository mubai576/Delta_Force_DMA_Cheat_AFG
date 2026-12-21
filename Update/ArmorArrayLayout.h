#pragma once

#include <cstddef>

namespace armor_data {

inline constexpr int kMaxInfoCount = 16;

inline int ValidInfoCount(int count) noexcept
{
    return count >= 0 && count <= kMaxInfoCount ? count : 0;
}

inline bool HasInfoSlot(int count, std::size_t index) noexcept
{
    return count >= 0 && count <= kMaxInfoCount && index < static_cast<std::size_t>(count);
}

} // namespace armor_data
