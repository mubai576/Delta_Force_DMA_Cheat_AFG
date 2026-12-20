#pragma once
// 基础类型模块：定义采集器通用的地址/读取回调与 16 字节坐标块。
// Reader 回调由 collector.cpp 绑定到驱动 Client::Read；Block
// 被坐标解码与各读取器复用。
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <type_traits>
#include <utility>

namespace dfcoord {
using Address = std::uint64_t;
// Reader is callable like the old std::function alias, and carries an optional
// invalidate() hook so cached readers (see Coordinates.cpp) can drop stale
// blocks before Watch::stable() re-reads for ABA checks.
struct Reader {
  std::function<bool(Address, void *, std::size_t)> fn;
  std::function<void()> invalidate;
  Reader() = default;
  Reader(const Reader &) = default;
  Reader(Reader &&) = default;
  Reader &operator=(const Reader &) = default;
  Reader &operator=(Reader &&) = default;
  template <class F, class = std::enable_if_t<
                          !std::is_same_v<std::decay_t<F>, Reader>>>
  Reader(F &&f) : fn(std::forward<F>(f)) {}
  bool operator()(Address address, void *out, std::size_t size) const {
    return fn && fn(address, out, size);
  }
  explicit operator bool() const { return static_cast<bool>(fn); }
};
struct Block {
  std::array<std::uint8_t, 16> bytes{};
  std::array<float, 3> xyz() const {
    std::array<float, 3> out{};
    std::memcpy(out.data(), bytes.data(), 12);
    return out;
  }
  bool operator==(const Block &other) const { return bytes == other.bytes; }
};
static_assert(sizeof(Block) == 16, "Block must contain exactly 16 bytes");
}  // namespace dfcoord