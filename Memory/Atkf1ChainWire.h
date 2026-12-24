#pragma once
// Declarative batch chained memory read protocol for the ATKF1 backend.
//
// Mirrors D:\Project\driver\ATKF1\shared\include\atkf1_wire.h:
//   ATKF1_LC_CMD_READ_CHAIN, ATKF1_READ_CHAIN_ITEM,
//   ATKF1_READ_CHAIN_BATCH_REQ/RESP, ATKF1_READ_CHAIN_RESULT.
//
// A chain item starts at BaseAddress and applies each signed Offsets[i]
// before reading a pointer (8 bytes, or 4 bytes with kFlagPtr32). The final
// value is read at (last pointer + FinalOffset) for FinalLength bytes.
// With kFlagVirtual each address is translated through Dtb; without it the
// addresses are physical. Virtual intermediate pointers are rejected when
// null/non-canonical unless kFlagNoNullCheck is set.
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace atkf1_chain {

inline constexpr std::uint64_t kLcCommandReadChain = 0x41544B4600000001ULL;
inline constexpr std::uint32_t kMaxHops = 16u;
inline constexpr std::uint32_t kMaxItems = 256u;
inline constexpr std::uint32_t kMaxFinalBytes = 64u * 1024u;
inline constexpr std::uint32_t kMaxTotalBytes = 3u * 1024u * 1024u;

enum Flags : std::uint32_t {
  kFlagPhysical = 0u,
  kFlagVirtual = 1u << 0,
  kFlagPtr32 = 1u << 1,
  kFlagNoNullCheck = 1u << 2,
};
inline constexpr std::uint32_t kKnownFlags =
    kFlagVirtual | kFlagPtr32 | kFlagNoNullCheck;

enum Status : std::uint32_t {
  kStatusOk = 0u,
  kStatusInvalidParam = 1u,
  kStatusXlateFailed = 2u,
  kStatusReadFailed = 3u,
  kStatusNullPointer = 4u,
};

inline const char* StatusName(std::uint32_t status) {
  switch (status) {
    case kStatusOk: return "ok";
    case kStatusInvalidParam: return "invalid_param";
    case kStatusXlateFailed: return "xlate_failed";
    case kStatusReadFailed: return "read_failed";
    case kStatusNullPointer: return "null_pointer";
    default: return "unknown";
  }
}

struct Item {
  std::uint64_t dtb = 0;  // 0 -> use the active process DTB
  std::uint64_t baseAddress = 0;
  std::int64_t finalOffset = 0;
  std::uint32_t flags = kFlagVirtual;
  std::uint32_t hopCount = 0;
  std::uint32_t finalLength = 0;
  std::int64_t offsets[kMaxHops] = {};
  void* outputBuffer = nullptr;
};

struct Result {
  std::uint32_t status = kStatusInvalidParam;
  std::uint32_t failedHop = 0;
  std::uint32_t bytesRead = 0;
  std::uint64_t resolvedAddress = 0;
};

#pragma pack(push, 8)
struct WireItem {
  std::uint64_t dtb;
  std::uint64_t baseAddress;
  std::int64_t finalOffset;
  std::uint32_t flags;
  std::uint32_t hopCount;
  std::uint32_t finalLength;
  std::uint32_t reserved;
  std::int64_t offsets[kMaxHops];
};

struct WireRequestHeader {
  std::uint32_t itemCount;
  std::uint32_t totalFinalBytes;
};

struct WireResult {
  std::uint32_t status;
  std::uint32_t failedHop;
  std::uint32_t bytesRead;
  std::uint32_t dataOffset;
  std::uint64_t resolvedAddress;
};

struct WireResponseHeader {
  std::uint32_t itemCount;
  std::uint32_t dataSectionOffset;
  std::uint32_t dataSectionLength;
  std::uint32_t reserved;
};
#pragma pack(pop)

static_assert(sizeof(WireItem) == 168, "ATKF1_READ_CHAIN_ITEM size mismatch");
static_assert(sizeof(WireResult) == 24, "ATKF1_READ_CHAIN_RESULT size mismatch");
static_assert(sizeof(WireRequestHeader) == 8, "chain request header size mismatch");
static_assert(sizeof(WireResponseHeader) == 16, "chain response header size mismatch");

inline bool IsValidItem(const Item& item) {
  return (item.flags & ~kKnownFlags) == 0u &&
         item.hopCount <= kMaxHops &&
         item.finalLength != 0u &&
         item.finalLength <= kMaxFinalBytes &&
         item.outputBuffer != nullptr;
}

// Builds one wire request. The caller is responsible for splitting batches to
// kMaxItems / kMaxTotalBytes; item.dtb == 0 is replaced with defaultDtb.
inline bool BuildRequest(const Item* items, std::size_t count,
                         std::uint64_t defaultDtb,
                         std::vector<std::uint8_t>* out) {
  if (!items || !out || count == 0u || count > kMaxItems) return false;
  std::uint64_t totalFinalBytes = 0u;
  for (std::size_t i = 0; i < count; ++i) {
    if (!IsValidItem(items[i])) return false;
    const std::uint64_t dtb = items[i].dtb ? items[i].dtb : defaultDtb;
    if ((items[i].flags & kFlagVirtual) != 0u && dtb == 0u) return false;
    totalFinalBytes += items[i].finalLength;
    if (totalFinalBytes > kMaxTotalBytes) return false;
  }

  const std::size_t headerBytes = sizeof(WireRequestHeader);
  const std::size_t totalBytes = headerBytes + count * sizeof(WireItem);
  out->assign(totalBytes, 0u);

  WireRequestHeader header{};
  header.itemCount = static_cast<std::uint32_t>(count);
  header.totalFinalBytes = static_cast<std::uint32_t>(totalFinalBytes);
  std::memcpy(out->data(), &header, headerBytes);

  for (std::size_t i = 0; i < count; ++i) {
    const Item& src = items[i];
    WireItem wire{};
    wire.dtb = src.dtb ? src.dtb : defaultDtb;
    wire.baseAddress = src.baseAddress;
    wire.finalOffset = src.finalOffset;
    wire.flags = src.flags;
    wire.hopCount = src.hopCount;
    wire.finalLength = src.finalLength;
    wire.reserved = 0u;
    if (src.hopCount != 0u) {
      std::memcpy(wire.offsets, src.offsets,
                  static_cast<std::size_t>(src.hopCount) * sizeof(std::int64_t));
    }
    std::memcpy(out->data() + headerBytes + i * sizeof(WireItem),
                &wire, sizeof(wire));
  }
  return true;
}

// Validates a wire response and copies successful item payloads into
// items[i].outputBuffer. On protocol error returns false; results may have
// been partially filled and should be discarded by the caller.
inline bool ParseResponse(const std::uint8_t* response,
                          std::size_t responseBytes,
                          const Item* items, std::size_t count,
                          Result* results) {
  if (!response || !items || !results || count == 0u || count > kMaxItems) {
    return false;
  }
  const std::size_t headerBytes = sizeof(WireResponseHeader);
  const std::size_t resultsBytes = count * sizeof(WireResult);
  if (responseBytes < headerBytes + resultsBytes) return false;

  WireResponseHeader header{};
  std::memcpy(&header, response, headerBytes);
  if (header.itemCount != count) return false;
  if (header.dataSectionOffset < headerBytes + resultsBytes) return false;
  if (header.dataSectionOffset > responseBytes) return false;
  if (header.dataSectionLength > responseBytes - header.dataSectionOffset) {
    return false;
  }

  std::uint64_t totalFinalBytes = 0u;
  for (std::size_t i = 0; i < count; ++i) {
    if (!IsValidItem(items[i])) return false;
    totalFinalBytes += items[i].finalLength;
  }
  if (header.dataSectionLength > totalFinalBytes) return false;

  const std::uint8_t* resultBase = response + headerBytes;
  const std::uint8_t* dataBase = response + header.dataSectionOffset;
  for (std::size_t i = 0; i < count; ++i) {
    WireResult wire{};
    std::memcpy(&wire, resultBase + i * sizeof(WireResult), sizeof(wire));
    if (wire.status > kStatusNullPointer) return false;

    Result result{};
    result.status = wire.status;
    result.failedHop = wire.failedHop;
    result.bytesRead = wire.bytesRead;
    result.resolvedAddress = wire.resolvedAddress;

    if (wire.status == kStatusOk) {
      if (wire.bytesRead != items[i].finalLength) return false;
      if (wire.dataOffset > header.dataSectionLength) return false;
      if (wire.bytesRead > header.dataSectionLength - wire.dataOffset) {
        return false;
      }
      if (wire.bytesRead != 0u) {
        std::memcpy(items[i].outputBuffer,
                    dataBase + wire.dataOffset, wire.bytesRead);
      }
    } else if (wire.bytesRead != 0u) {
      return false;
    }
    results[i] = result;
  }
  return true;
}

}  // namespace atkf1_chain
