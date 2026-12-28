#pragma once
// Position 基础类型模块：定义采集器通用的地址/读取回调与 16 字节位置块。
// Reader 回调由 collector.cpp 绑定到驱动 Client::Read；Block
// 被坐标解码与各读取器复用。
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <type_traits>
#include <utility>

namespace dfposition {
using Address = std::uint64_t;
struct ReadSpan {
  Address address = 0;
  std::size_t size = 0;
};
// Declarative pointer-chain read used by cached readers (ATK backend):
// apply Offsets[0..hopCount) to Base and read a pointer after each offset,
// then read FinalLength bytes at (last pointer + FinalOffset). FinalLength 0
// resolves the final address without reading data. parentIndex == -1 marks a
// root chain; otherwise the chain starts at the earlier chain's resolved
// address (see the ATK READ_CHAIN parent/child fan-out).
inline constexpr std::size_t kMaxReadChainHops = 16;
struct ReadChain {
  Address base = 0;
  std::int64_t finalOffset = 0;
  std::size_t finalLength = 0;
  std::uint32_t hopCount = 0;
  std::int32_t parentIndex = -1;
  std::int64_t offsets[kMaxReadChainHops] = {};
};
// Reader is callable like the old std::function alias, and carries optional
// hooks for cached readers (see Positions.cpp):
//  - invalidate()      drop volatile blocks, keep session-static module blocks
//  - invalidateAll()   drop every cached block (used by Watch::stable ABA checks)
//  - prefetch()        fetch all needed blocks in one scatter batch
//  - chainPrefetch()   resolve dependent pointer chains in one ATK batch
//  - pin()             keep a validated session-static block across invalidations
struct Reader {
  std::function<bool(Address, void *, std::size_t)> fn;
  std::function<void()> invalidate;
  std::function<void()> invalidateAll;
  std::function<void(const ReadSpan *, std::size_t)> prefetch;
  std::function<void(const ReadChain *, std::size_t)> chainPrefetch;
  std::function<void(Address)> pin;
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
}  // namespace dfposition
