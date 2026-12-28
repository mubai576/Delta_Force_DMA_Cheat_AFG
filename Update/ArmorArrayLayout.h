#pragma once

#include <cstddef>

namespace armor_data {

// 当前构建中角色护具信息数组允许的最大元素数。
// 超界计数视为读取异常，而不是按截断值继续解释。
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
