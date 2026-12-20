#pragma once
// +3187660 backend 算术模块：由 coord_decoder.hpp 的 Decode()
// 直接索引分支调用。
#include "coord_core.hpp"

namespace coord_20261105 {
// 精确对应本次提供的 +3187660 backend 算术，不负责外层分流或获取密钥。
// input 对应入口 XMM1 的完整 16 字节，key 对应入口 R8，packedAux 对应入口 R9。
// 本函数已拿到 key，因此不需要 RootComponent、bank、context 或线程 TLS 指针。
inline Block DecodeBackend3187660(Block input, std::uint64_t key,
                                  std::uint64_t packedAux) {
  // +3187678 / +3187680：只使用 R9 的最高 16 位，低 48 位在本函数内不使用。
  const auto sizeTag = static_cast<std::uint16_t>(packedAux >> 48);

  // 低 8 字节无条件执行十轮运算；key == 0 或 key == 1 也不例外。
  DecodePair(input.data(), key);

  // +318788C / +318788F：恰好等于 0x10 才处理高 8 字节。
  // 每个 8 字节块独立重置轮常量；其他标记原样保留输入的高 8 字节。
  if (sizeTag == 0x10u) {
    DecodePair(input.data() + 8, key);
  }
  return input;
}
}  // namespace coord_20261105
