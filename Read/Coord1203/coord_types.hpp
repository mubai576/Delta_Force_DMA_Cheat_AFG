#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>

namespace dfcoord {
using Address = std::uint64_t;
using Reader = std::function<bool(Address, void*, std::size_t)>;
struct Block {
    std::array<std::uint8_t,16> bytes{};
    std::array<float,3> xyz() const {
        std::array<float,3> out{};
        std::memcpy(out.data(),bytes.data(),12);
        return out;
    }
    bool operator==(const Block& other) const { return bytes==other.bytes; }
};
static_assert(sizeof(Block)==16,"Block must contain exactly 16 bytes");
} // namespace dfcoord