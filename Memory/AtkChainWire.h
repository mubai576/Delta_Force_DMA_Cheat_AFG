#pragma once
// Declarative batch chained memory read protocol for the ATK backend.
//
// Mirrors D:\Project\driver\ATKF1\shared\include\ATK_wire.h:
//   ATK_LC_CMD_READ_CHAIN, ATK_READ_CHAIN_ITEM,
//   ATK_READ_CHAIN_BATCH_REQ/RESP, ATK_READ_CHAIN_RESULT.
//
// A chain item starts at BaseAddress and applies each signed Offsets[i]
// before reading a pointer (8 bytes, or 4 bytes with kFlagPtr32). The final
// value is read at (last pointer + FinalOffset) for FinalLength bytes, which
// may be 0 to only resolve the final address. With kFlagVirtual each address
// is translated through Dtb; without it the addresses are physical. Virtual
// intermediate pointers are rejected when null/non-canonical unless
// kFlagNoNullCheck is set.
//
// Parent/child fan-out: when kFlagHasParent is set, ParentIndex must name an
// earlier item in the same batch. The child continues from the parent's
// resolved address instead of BaseAddress; when its Dtb is 0 it inherits the
// parent's effective DTB. If the parent fails, the child reports
// kStatusParentFailed. Items are grouped into parent/child trees and a tree
// must never be split across batches.
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

// ATK 链式读取协议镜像：与驱动侧线格式保持一致，只放纯数据结构和校验辅助，
// 不依赖 VMM/ATK 运行库，便于协议测试。
namespace atk_chain {

inline constexpr std::uint64_t kLcCommandReadChain = 0x41544B4600000001ULL;
inline constexpr std::uint32_t kMaxHops = 16u;
inline constexpr std::uint32_t kMaxItems = 256u;
inline constexpr std::uint32_t kMaxFinalBytes = 64u * 1024u;
inline constexpr std::uint32_t kMaxTotalBytes = 3u * 1024u * 1024u;
// VMEXIT 通道单次请求/响应上限（与 ATK_VMEXIT_MAILBOX_MAX_BYTES 一致）。
inline constexpr std::uint32_t kVmExitMaxMailboxBytes = 64u * 1024u;
inline constexpr std::uint32_t kVmExitTransportHeaderBytes = 32u;
inline constexpr std::size_t kVmExitMaxItems = 64u;

enum Flags : std::uint32_t {
  kFlagPhysical = 0u,
  kFlagVirtual = 1u << 0,
  kFlagPtr32 = 1u << 1,
  kFlagNoNullCheck = 1u << 2,
  kFlagHasParent = 1u << 3,
};
inline constexpr std::uint32_t kKnownFlags =
    kFlagVirtual | kFlagPtr32 | kFlagNoNullCheck | kFlagHasParent;

enum Status : std::uint32_t {
  kStatusOk = 0u,
  kStatusInvalidParam = 1u,
  kStatusXlateFailed = 2u,
  kStatusReadFailed = 3u,
  kStatusNullPointer = 4u,
  kStatusParentFailed = 5u,
};

inline const char* StatusName(std::uint32_t status) {
  switch (status) {
    case kStatusOk: return "ok";
    case kStatusInvalidParam: return "invalid_param";
    case kStatusXlateFailed: return "xlate_failed";
    case kStatusReadFailed: return "read_failed";
    case kStatusNullPointer: return "null_pointer";
    case kStatusParentFailed: return "parent_failed";
    default: return "unknown";
  }
}

struct Item {
  std::uint64_t dtb = 0;  // 0 -> active process DTB (root) or inherit parent DTB
  std::uint64_t baseAddress = 0;  // ignored when kFlagHasParent is set
  std::int64_t finalOffset = 0;
  std::uint32_t flags = kFlagVirtual;
  std::uint32_t hopCount = 0;
  std::int32_t parentIndex = 0;  // earlier item index when kFlagHasParent
  std::uint32_t finalLength = 0;  // 0 -> resolve address only, no data read
  std::int64_t offsets[kMaxHops] = {};
  void* outputBuffer = nullptr;  // required when finalLength != 0
};

struct Result {
  std::uint32_t status = kStatusInvalidParam;
  std::uint32_t failedHop = 0;
  std::uint32_t bytesRead = 0;
  std::uint64_t resolvedAddress = 0;
};

#pragma pack(push, 8)
// ATK_READ_CHAIN_ITEM (168 bytes); ParentIndex lives at offset 36.
struct WireItem {
  std::uint64_t dtb;
  std::uint64_t baseAddress;
  std::int64_t finalOffset;
  std::uint32_t flags;
  std::uint32_t hopCount;
  std::uint32_t finalLength;
  std::int32_t parentIndex;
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

static_assert(sizeof(WireItem) == 168, "ATK_READ_CHAIN_ITEM size mismatch");
static_assert(offsetof(WireItem, parentIndex) == 36,
              "ATK_READ_CHAIN_ITEM ParentIndex offset mismatch");
static_assert(sizeof(WireResult) == 24, "ATK_READ_CHAIN_RESULT size mismatch");
static_assert(sizeof(WireRequestHeader) == 8, "chain request header size mismatch");
static_assert(sizeof(WireResponseHeader) == 16, "chain response header size mismatch");

// 单次 VMEXIT READ_CHAIN 响应（32B 传输头 + 16B 链头 + 24B/项结果 + 数据）
// 在给定项数下还能容纳的最大数据字节数。
constexpr std::uint64_t VmExitChainDataBudget(std::size_t item_count) {
  if (item_count == 0u || item_count > kVmExitMaxItems) return 0u;
  const std::uint64_t fixed =
      kVmExitTransportHeaderBytes + sizeof(WireResponseHeader) +
      static_cast<std::uint64_t>(item_count) * sizeof(WireResult);
  if (fixed >= kVmExitMaxMailboxBytes) return 0u;
  return kVmExitMaxMailboxBytes - fixed;
}

inline bool HasParent(const Item& item) {
  return (item.flags & kFlagHasParent) != 0u;
}

inline bool IsValidItem(const Item& item) {
  if ((item.flags & ~kKnownFlags) != 0u || item.hopCount > kMaxHops ||
      item.finalLength > kMaxFinalBytes) {
    return false;
  }
  if (item.finalLength != 0u && item.outputBuffer == nullptr) return false;
  if (HasParent(item)) {
    if (item.parentIndex < 0) return false;
  } else if (item.parentIndex != 0) {
    return false;
  }
  return true;
}

// Resolves root-item DTB placeholders exactly like BuildRequest. Child items
// keep Dtb == 0 so the driver inherits the parent's effective DTB.
inline bool ApplyDefaultDtb(Item* items, std::size_t count,
                            std::uint64_t defaultDtb) {
  if (!items || count == 0u) return false;
  for (std::size_t i = 0; i < count; ++i) {
    const Item& item = items[i];
    if (!IsValidItem(item)) return false;
    if (!HasParent(item) && item.dtb == 0u &&
        (item.flags & kFlagVirtual) != 0u && defaultDtb == 0u) {
      return false;
    }
  }
  for (std::size_t i = 0; i < count; ++i) {
    Item& item = items[i];
    if (!HasParent(item) && item.dtb == 0u) {
      item.dtb = defaultDtb;
    }
  }
  return true;
}

// Builds one wire request. The caller is responsible for splitting batches to
// kMaxItems / kMaxTotalBytes without separating parents from their children;
// root item.dtb == 0 is replaced with defaultDtb. Child items with dtb == 0
// stay 0 so the driver inherits the parent's effective DTB.
inline bool BuildRequest(const Item* items, std::size_t count,
                         std::uint64_t defaultDtb,
                         std::vector<std::uint8_t>* out) {
  if (!items || !out || count == 0u || count > kMaxItems) return false;
  std::uint64_t totalFinalBytes = 0u;
  for (std::size_t i = 0; i < count; ++i) {
    const Item& item = items[i];
    if (!IsValidItem(item)) return false;
    const bool hasParent = HasParent(item);
    if (hasParent) {
      if (static_cast<std::size_t>(item.parentIndex) >= i) return false;
    } else if ((item.flags & kFlagVirtual) != 0u) {
      const std::uint64_t dtb = item.dtb ? item.dtb : defaultDtb;
      if (dtb == 0u) return false;
    }
    totalFinalBytes += item.finalLength;
    if (totalFinalBytes > kMaxTotalBytes) return false;
  }

  const std::size_t headerBytes = sizeof(WireRequestHeader);
  const std::size_t totalBytes = headerBytes + count * sizeof(WireItem);
  if (totalBytes > kMaxTotalBytes) return false;
  out->assign(totalBytes, 0u);

  WireRequestHeader header{};
  header.itemCount = static_cast<std::uint32_t>(count);
  header.totalFinalBytes = static_cast<std::uint32_t>(totalFinalBytes);
  std::memcpy(out->data(), &header, headerBytes);

  for (std::size_t i = 0; i < count; ++i) {
    const Item& src = items[i];
    const bool hasParent = HasParent(src);
    WireItem wire{};
    wire.dtb = hasParent ? src.dtb : (src.dtb ? src.dtb : defaultDtb);
    wire.baseAddress = src.baseAddress;
    wire.finalOffset = src.finalOffset;
    wire.flags = src.flags;
    wire.hopCount = src.hopCount;
    wire.finalLength = src.finalLength;
    wire.parentIndex = hasParent ? src.parentIndex : 0;
    if (src.hopCount != 0u) {
      std::memcpy(wire.offsets, src.offsets,
                  static_cast<std::size_t>(src.hopCount) * sizeof(std::int64_t));
    }
    std::memcpy(out->data() + headerBytes + i * sizeof(WireItem),
                &wire, sizeof(wire));
  }
  return true;
}

// Appends one already-validated caller batch to a coalesced request while
// rebasing its parent indices. Validation happens before mutation so a bad
// source batch never leaves a partially appended destination.
inline bool AppendCoalescedBatch(const Item* items, std::size_t count,
                                 std::vector<Item>* destination) {
  if (!items || !destination || count == 0u ||
      destination->size() > kMaxItems ||
      count > kMaxItems - destination->size()) {
    return false;
  }
  for (std::size_t i = 0u; i < count; ++i) {
    const Item& item = items[i];
    if (!IsValidItem(item)) return false;
    if (HasParent(item) &&
        static_cast<std::size_t>(item.parentIndex) >= i) {
      return false;
    }
  }
  const std::size_t base = destination->size();
  destination->reserve(base + count);
  for (std::size_t i = 0u; i < count; ++i) {
    Item item = items[i];
    if (HasParent(item)) {
      item.parentIndex += static_cast<std::int32_t>(base);
    }
    destination->push_back(item);
  }
  return true;
}

// Validates a wire response and copies successful item payloads into
// items[i].outputBuffer (zero-length items read no data). On protocol error
// returns false; results may have been partially filled and should be
// discarded by the caller.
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
    const Item& item = items[i];
    if (!IsValidItem(item)) return false;
    if (HasParent(item)) {
      if (static_cast<std::size_t>(item.parentIndex) >= i) return false;
    }
    totalFinalBytes += item.finalLength;
  }
  if (header.dataSectionLength > totalFinalBytes) return false;

  const std::uint8_t* resultBase = response + headerBytes;
  const std::uint8_t* dataBase = response + header.dataSectionOffset;
  for (std::size_t i = 0; i < count; ++i) {
    WireResult wire{};
    std::memcpy(&wire, resultBase + i * sizeof(WireResult), sizeof(wire));
    if (wire.status > kStatusParentFailed) return false;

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

// VMCALL/VMEXIT READ_CHAIN returns the kernel ATK_KERNEL_READ_CHAIN_RESP
// directly: its DataSectionOffset is measured from the start of the 32-byte
// ATK_RESP_HEADER. ParseResponse expects the ATK_READ_CHAIN_BATCH_RESP layout
// produced by the LcCommand adapter, where the offset is relative to the
// 16-byte chain header. Rebase after the transport header has been stripped.
inline bool RebaseVmExitChainResponse(std::uint8_t* response,
                                      std::size_t responseBytes) {
  constexpr std::uint32_t kVmExitResponseHeaderBytes = 32u;
  if (!response || responseBytes < sizeof(WireResponseHeader)) return false;
  WireResponseHeader header{};
  std::memcpy(&header, response, sizeof(header));
  if (header.dataSectionOffset < kVmExitResponseHeaderBytes) return false;
  header.dataSectionOffset -= kVmExitResponseHeaderBytes;
  std::memcpy(response, &header, sizeof(header));
  return true;
}

}  // namespace atk_chain
