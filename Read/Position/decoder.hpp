#pragma once
#include <cstring>
#include <unordered_set>
#include <vector>

#include "../../Game/Offsets.h"
#include "backend.hpp"
#include "key.hpp"
#include "shadow.hpp"
#include "types.hpp"

// 坐标解码核心模块。调用关系总览：
//   CollectorContext::DecodeRoot() ->
//   DecodeRootPosition()（root_decoder.hpp）
//     -> ExternalSnapshotDecoder::Decode() / DecodeCurrentValue() /
//     DecodeFastInline()
//   ExternalSnapshotDecoder::Decode() 负责 bank 快照路由，内部使用
//   ReadPackedKey()、 position_20261105::DecodeBackend3187660() 与 Watch 复核。
//
// 2026-12-03 read-only reconstruction for the current dispatcher and bank
// routes. This is an external read-only candidate: the game protects its key
// chain with a TLS guard; repeated reads below cannot replace that guard or
// prevent ABA.
namespace position_new {
using Address = dfposition::Address;
struct Result {
  bool ok = false;
  bool transformed = false;
  dfposition::Block value{};
  const char *reason = "unsupported";
  Address error_address = 0;
  std::uint32_t key_step = 0;
  std::uint32_t sample_attempts = 0, generation = 0;
  Address context = 0;
  std::uint64_t key = 0, aux = 0;
  position_20261105::Block source_input{};
  std::uint32_t shadow_category = 0;
  std::uint64_t shadow_slot = UINT64_MAX;
};
inline bool Ptr(Address p) {
  return p >= 0x10000 && p <= 0x7FFFFFFFFFFFULL;
}
inline dfposition::ReadChain ChainRead0(Address base, std::size_t length) {
  dfposition::ReadChain chain{};
  chain.base = base;
  chain.finalLength = length;
  return chain;
}
inline dfposition::ReadChain ChainRead1(Address base, std::int64_t offset0,
                                     std::int64_t finalOffset,
                                     std::size_t length) {
  dfposition::ReadChain chain{};
  chain.base = base;
  chain.hopCount = 1;
  chain.offsets[0] = offset0;
  chain.finalOffset = finalOffset;
  chain.finalLength = length;
  return chain;
}
inline dfposition::ReadChain ChainRead2(Address base, std::int64_t offset0,
                                     std::int64_t offset1,
                                     std::int64_t finalOffset,
                                     std::size_t length) {
  dfposition::ReadChain chain{};
  chain.base = base;
  chain.hopCount = 2;
  chain.offsets[0] = offset0;
  chain.offsets[1] = offset1;
  chain.finalOffset = finalOffset;
  chain.finalLength = length;
  return chain;
}
// Child chains start at an earlier chain's resolved address (ATK READ_CHAIN
// parent/child fan-out), sharing shared prefix hops without re-reading them.
inline dfposition::ReadChain ChainChild0(std::int32_t parentIndex,
                                      std::int64_t finalOffset,
                                      std::size_t length) {
  dfposition::ReadChain chain{};
  chain.parentIndex = parentIndex;
  chain.finalOffset = finalOffset;
  chain.finalLength = length;
  return chain;
}
inline dfposition::ReadChain ChainChild1(std::int32_t parentIndex,
                                      std::int64_t offset0,
                                      std::int64_t finalOffset,
                                      std::size_t length) {
  dfposition::ReadChain chain = ChainChild0(parentIndex, finalOffset, length);
  chain.hopCount = 1;
  chain.offsets[0] = offset0;
  return chain;
}
// Fetch the packed-key header (context+0x10) and first node key in one chain
// request. When count <= 1 this is the whole key read; larger chains fall back
// to the normal loop after the header is available.
inline void PrefetchPackedKey(const dfposition::Reader &reader, Address context) {
  if (!reader.chainPrefetch || !position_20261105::KeyPointer(context, 0x1c))
    return;
  std::array<dfposition::ReadChain, 2> chains{};
  chains[0] = ChainRead0(context + 0x10, 12);
  chains[1] = ChainRead1(context, 0x10, 0, 8);
  reader.chainPrefetch(chains.data(), chains.size());
}
// 单次读取快照：记录每个已读地址的字节副本，stable() 重新读取并逐字节比较，
// 用于发现读取期间发生的 ABA/节点替换；被 DecodeFastInline 与
// ExternalSnapshotDecoder 使用。
struct Watch {
  struct Item {
    Address address = 0;
    std::uint32_t size = 0;
    std::array<std::uint8_t, 64> bytes{};
  };
  static constexpr std::size_t kInlineMax = 64;
  const dfposition::Reader &reader;
  std::vector<Item> items;
  bool bytes(Address a, void *out, size_t n) {
    if (!n || n > kInlineMax || !Ptr(a) || n - 1 > 0x7FFFFFFFFFFFULL - a ||
        !reader(a, out, n))
      return false;
    Item item{};
    item.address = a;
    item.size = static_cast<std::uint32_t>(n);
    std::memcpy(item.bytes.data(), out, n);
    items.push_back(std::move(item));
    return true;
  }
  template <class T>
  bool get(Address a, T &v) {
    return bytes(a, &v, sizeof(v));
  }
  bool stable() const {
    // Drop every block/read cache before re-reading; otherwise a cached reader
    // would return the first sample again and mask ABA/snapshot changes. This
    // must also drop session-static pinned blocks because they are Watch items.
    if (reader.invalidateAll) reader.invalidateAll();
    else if (reader.invalidate) reader.invalidate();
    // Re-read all watched spans in one scatter batch, then compare from the
    // cache. This turns N sequential round trips into one request while keeping
    // every byte a fresh live sample.
    if (reader.prefetch && !items.empty()) {
      if (items.size() <= kInlineMax) {
        std::array<dfposition::ReadSpan, kInlineMax> spans{};
        for (std::size_t i = 0; i < items.size(); ++i)
          spans[i] = dfposition::ReadSpan{items[i].address, items[i].size};
        reader.prefetch(spans.data(), items.size());
      } else {
        std::vector<dfposition::ReadSpan> spans;
        spans.reserve(items.size());
        for (const auto &i : items)
          spans.push_back(dfposition::ReadSpan{i.address, i.size});
        reader.prefetch(spans.data(), spans.size());
      }
    }
    std::array<std::uint8_t, kInlineMax> b{};
    for (const auto &i : items) {
      if (!reader(i.address, b.data(), i.size) ||
          std::memcmp(b.data(), i.bytes.data(), i.size) != 0)
        return false;
    }
    return true;
  }
};

// 旧版 fast-inline 路径：需 --tid 提供目标线程 TLS，仅支持非 bank6 的动态分支。
// 调用方：DecodeRootPosition() 在 snapshot/current 路径均失败时回退调用。
inline Result DecodeFastInline(const dfposition::Reader &reader, Address base,
                               Address root, Address tls) {
  Result r{};
  if (reader.invalidate) reader.invalidate();
  Watch w{reader, {}};
  w.items.reserve(24);
  if (!Ptr(root) || root > 0x7FFFFFFFFFFFULL - 0x244) {
    r.reason = "invalid root";
    return r;
  }
  if (!Ptr(tls)) {
    r.reason = "requires --tid with readable game TLS";
    return r;
  }
  unsigned char h[4]{};
  position_20261105::Block in{};
  if (!w.bytes(root + 0x240, h, 4) ||
      !w.bytes(root + 0x220, in.data(), in.size())) {
    r.reason = "input unreadable";
    return r;
  }
  unsigned index = h[0] | (unsigned(h[1]) << 8), bankIndex = index >> 13,
           selector = (h[3] >> 3) & 1;
  if (!h[2] || index == 0xffff) {
    r.reason = "not in old caller encrypted branch";
    return r;
  }
  if (!(h[3] & 1) || bankIndex == 6) {
    r.reason = "different dispatch path unsupported";
    return r;
  }
  Address bank = base + position_current::BankBaseRva +
                 position_current::BankStride * bankIndex,
          backend = 0, context = 0, table = 0, desc = 0, guard = 0;
  std::uint8_t bankFlag = 0, ctxFlag = 0, guardIndex = 0, init = 0,
               descFlag = 0;
  std::uint32_t threadBank = 0;
  if (!w.get(bank + position_current::BankCallbackFlagOffset, bankFlag) ||
      !w.get(base + position_current::BackendGlobalRva, backend) ||
      !w.get(bank + position_current::ContextPrimaryOffset, context) ||
      !Ptr(context) || !w.get(context + 0xc, ctxFlag) ||
      !w.get(context + 0x1c, guardIndex) ||
      !w.get(tls + 0x80 + 8ULL * guardIndex, guard)) {
    r.reason = "dispatch context unreadable";
    return r;
  }
  if (bankFlag || backend != base + position_current::ExpectedBackendRva ||
      ctxFlag || !Ptr(guard)) {
    r.reason = "not fast-inline dispatch";
    return r;
  }
  if (selector &&
      (!w.get(tls + 0x350, init) || !init || !w.get(tls + 0x160, threadBank) ||
       threadBank != bankIndex)) {
    r.reason = "snapshot path or TLS not initialized";
    return r;
  }
  if (!w.get(bank + position_current::MetadataTablesOffset + 0x18ULL * selector,
             table) ||
      !Ptr(table)) {
    r.reason = "metadata table unreadable";
    return r;
  }
  Address record = table + 0x28ULL * (index & 0xfff);
  std::uint16_t size = 0;
  if (!w.get(record + 0x18, desc) || !Ptr(desc) || !w.get(desc + 3, descFlag) ||
      !w.get(record + 8, size)) {
    r.reason = "metadata unreadable";
    return r;
  }
  if (!(descFlag & 4)) {
    if (!w.stable()) {
      r.reason = "snapshot changed";
      return r;
    }
    std::memcpy(r.value.bytes.data(), in.data(), 16);
    r.ok = true;
    r.reason = "fast-inline unchanged (candidate)";
    return r;
  }
  PrefetchPackedKey(reader, context);
  const auto key_result = position_20261105::ReadKey3189410(
      [&](Address a, void *out, std::size_t n) { return w.bytes(a, out, n); },
      context);
  if (!key_result) {
    r.error_address = key_result.fault_address;
    r.key_step = key_result.step;
    // A failed key read isn't automatically a corrupt chain: preserve a
    // distinct observed-change result where the preceding reads differ.
    r.reason = w.stable() ? position_20261105::KeyStatusName(key_result.status)
                          : "key data changed during read";
    return r;
  }
  const auto key = key_result.key;
  auto out = position_20261105::DecodeBackend3187660(
      in, key, (std::uint64_t(size) << 48) | desc);
  if (!w.stable()) {
    r.reason = "snapshot changed";
    return r;
  }
  std::memcpy(r.value.bytes.data(), out.data(), 16);
  r.ok = true;
  r.transformed = true;
  r.reason = "fast-inline (candidate, not game-verified)";
  return r;
}

// bankIndex!=6 快速路径与 bankIndex==6 专用路径共用的当前值算术解码。
// 调用方：DecodeRootPosition() 与
// ExternalSnapshotDecoder::Decode()；只读内存，不调用游戏函数。 Read-only
// reconstruction of the current-value arithmetic shared by the bankIndex!=6
// fast route and the bankIndex==6 dedicated route.  It never calls a game
// function; both key samples and every routing input must remain stable.
inline Result DecodeCurrentValue(
    const dfposition::Reader &reader, Address base, Address root,
    const position_shadow::ShadowContext *shadow = nullptr) {
  Result r{};
  if (reader.invalidate) reader.invalidate();
  Watch w{reader, {}};
  w.items.reserve(32);
  if (!Ptr(base) || !Ptr(root) || root > 0x7FFFFFFFFFFFULL - 0x244) {
    r.reason = "invalid root/module";
    return r;
  }

  std::array<std::uint8_t, 4> h{};
  position_20261105::Block input{};
  if (!w.bytes(root + 0x240, h.data(), h.size()) ||
      !w.bytes(root + 0x220, input.data(), input.size())) {
    r.reason = "current-value input unreadable";
    return r;
  }
  const unsigned index = h[0] | (unsigned(h[1]) << 8);
  if (!h[2] || index == 0xffff) {
    r.reason = "handler left encrypted branch";
    return r;
  }
  if (!(h[3] & 1)) {
    const auto output =
        position_20261105::DecodeBackend3187660(input, index, index);
    if (!w.stable()) {
      r.reason = "direct-index input changed";
      return r;
    }
    std::memcpy(r.value.bytes.data(), output.data(), 16);
    r.ok = true;
    r.transformed = true;
    r.reason = "direct-index";
    return r;
  }

  const unsigned bank_index = index >> 13;
  const unsigned entry_index = index & 0xfff;
  const unsigned selector = (h[3] >> 3) & 1;
  const Address bank = base + position_current::BankBaseRva +
                       position_current::BankStride * bank_index;
  if (reader.chainPrefetch) {
    std::array<dfposition::ReadChain, 3> chains{};
    std::size_t count = 0;
    if (bank_index != 6) {
      chains[count++] =
          ChainRead0(bank + position_current::BankCallbackFlagOffset, 1);
    }
    const Address metaSlot =
        bank + position_current::MetadataTablesOffset + 0x18ULL * selector;
    // Resolve the metadata table pointer once; the record read continues from
    // that resolved address as a zero-length parent/child fan-out.
    const std::int32_t metadataParent = static_cast<std::int32_t>(count);
    chains[count++] = ChainRead1(metaSlot, 0, 0, 0);
    chains[count++] = ChainChild0(
        metadataParent,
        static_cast<std::int64_t>(0x28ULL * entry_index), 0x28);
    reader.chainPrefetch(chains.data(), count);
  }
  std::uint8_t bank_flag = 0;
  if (bank_index != 6) {
    if (!w.get(bank + position_current::BankCallbackFlagOffset, bank_flag)) {
      r.reason = "current-value bank flag unreadable";
      return r;
    }
  }
  Address table = 0;
  std::array<std::uint8_t, 0x28> record{};
  if (!w.get(bank + position_current::MetadataTablesOffset + 0x18ULL * selector,
             table) ||
      !Ptr(table) ||
      !w.bytes(table + 0x28ULL * entry_index, record.data(), record.size())) {
    r.reason = "current-value metadata unreadable";
    return r;
  }

  Address source = 0, descriptor = 0;
  std::uint16_t size = 0;
  std::memcpy(&source, record.data(), 8);
  std::memcpy(&size, record.data() + 8, 2);
  std::memcpy(&descriptor, record.data() + 0x18, 8);
  if (source != root + 0x220 || descriptor != root + 0x240 ||
      !Ptr(descriptor)) {
    r.reason = "current-value metadata ownership mismatch";
    return r;
  }
  std::uint8_t descriptor_flags = 0;
  if (!w.get(descriptor + 3, descriptor_flags)) {
    r.reason = "descriptor flags unreadable";
    return r;
  }
  if (!(descriptor_flags & 4)) {
    if (!w.stable()) {
      r.reason = "unchanged input changed";
      return r;
    }
    std::memcpy(r.value.bytes.data(), input.data(), 16);
    r.ok = true;
    r.reason = "current-value unchanged";
    return r;
  }

  const auto handle_ace_route = [&](const char *fallback_reason) -> Result {
    std::memcpy(&r.shadow_category, record.data() + 0x10,
                sizeof(r.shadow_category));
    if (shadow && shadow->valid)
      r.shadow_slot = shadow->LookupCategorySlot(r.shadow_category);
    if (record[0x0D] == 0) {
      if (!w.stable()) {
        r.reason = "current-value snapshot changed";
        return r;
      }
      std::memcpy(r.value.bytes.data(), input.data(), 16);
      r.ok = true;
      r.transformed = false;
      r.reason = "ace-shadow-record0d-inactive";
      r.aux = (std::uint64_t(size) << 48) | descriptor;
      r.source_input = input;
      return r;
    }
    if (shadow) {
      // Shadow map/slot reads share the block cache with the Watch reads
      // above; drop them so callback decoding sees the same live state as the
      // following stable() check.
      if (reader.invalidate) reader.invalidate();
      std::array<std::uint8_t, 16> out_bytes{};
      bool transformed = false;
      const char *reason = fallback_reason;
      if (shadow->TryHandleCallback(reader, record, input, out_bytes,
                                    transformed, reason, &r.shadow_category,
                                    &r.shadow_slot)) {
        if (!w.stable()) {
          r.reason = "current-value snapshot changed";
          return r;
        }
        std::memcpy(r.value.bytes.data(), out_bytes.data(), 16);
        r.ok = true;
        r.transformed = transformed;
        r.reason = reason;
        r.aux = (std::uint64_t(size) << 48) | descriptor;
        r.source_input = input;
        return r;
      }
      r.reason = reason;
      return r;
    }
    r.reason = fallback_reason;
    return r;
  };

  if (bank_index != 6 && bank_flag != 0) {
    return handle_ace_route(
        "ace shadow callback route unsupported (bank+0x1F0!=0)");
  }

  // bank 6 chooses +0x258 only for type==1; type==3 enters the ACE shadow
  // callback (A1-1); every other type uses +0x268. Normal banks use +0x258 on
  // the fast current-value path.
  const std::uint8_t type = record[0x14];
  if (bank_index == 6 && type == 3) {
    return handle_ace_route(
        "ace shadow callback route unsupported (bank6 type==3)");
  }
  const Address context_offset = (bank_index == 6 && type != 1)
                                     ? position_current::ContextSecondaryOffset
                                     : position_current::ContextPrimaryOffset;
  if (reader.chainPrefetch) {
    std::array<dfposition::ReadChain, 2> chains{};
    // Parent resolves `context` and loads context[0..8) (vtable pointer);
    // ChainPrefetch also caches the raw context pointer at bank+context_offset.
    chains[0] = ChainRead1(bank + context_offset, 0, 0, 8);
    // Child starts at context, dereferences vtable and reads key_getter.
    chains[1] = ChainChild1(0, 0, 8, 8);
    reader.chainPrefetch(chains.data(), chains.size());
  }
  Address context = 0, vtable = 0, key_getter = 0;
  if (!w.get(bank + context_offset, context) || !Ptr(context) ||
      !w.get(context, vtable) || !Ptr(vtable) ||
      !w.get(vtable + 8, key_getter) || !Ptr(key_getter)) {
    r.reason = "current-value context unreadable";
    return r;
  }

  PrefetchPackedKey(reader, context);
  const auto first = position_20261105::ReadKey3189410(
      [&](Address a, void *out, std::size_t n) { return w.bytes(a, out, n); },
      context);
  if (!first) {
    r.reason = position_20261105::KeyStatusName(first.status);
    r.key_step = first.step;
    r.error_address = first.fault_address;
    return r;
  }
  // This second sample must be a live re-read, not the block cache filled by
  // the first Watch sample, or the double-sample guard compares stale bytes.
  if (reader.invalidate) reader.invalidate();
  PrefetchPackedKey(reader, context);
  const auto second = position_20261105::ReadKey3189410(reader, context);
  if (!second || first.key != second.key || first.count != second.count) {
    r.reason = "current-value key samples differ";
    return r;
  }
  // 2026-12-17 live disassembly (A1-2/A1-3/A2-1/A2-2) confirmed record+0x0D
  // is only checked on ACE callback paths, not on K!=1 XTEA routes.
  if (first.key == 1) {
    return handle_ace_route("ace shadow callback route unsupported (key==1)");
  }
  if (!w.stable()) {
    r.reason = "current-value snapshot changed";
    return r;
  }

  const auto output = position_20261105::DecodeBackend3187660(
      input, first.key, (std::uint64_t(size) << 48) | descriptor);
  std::memcpy(r.value.bytes.data(), output.data(), 16);
  r.ok = true;
  r.transformed = true;
  r.reason =
      bank_index == 6 ? "bank6-current-value" : "normal-bank-current-value";
  r.context = context;
  r.key = first.key;
  r.aux = (std::uint64_t(size) << 48) | descriptor;
  r.source_input = input;
  return r;
}
}  // namespace position_new

#include <array>
#include <chrono>
#include <cmath>

// 2026-12-03 外部只读解码：复用各 bank 的已发布快照，不借用游戏线程 TLS。
// 不调用游戏函数、不写引用计数或 TLS guard、不暂停游戏。
// 双采样不是原函数的生命周期锁；结果仍需与同次游戏 CALL 对照才能完成最终验证。
namespace position_new {

// 每节点一次读取，降低逐字段读取时跨越节点回收/替换的概率。
// 此函数单独返回的 key 不可靠，必须经过下面同一快照的两次独立采样比较。
// 从打包节点链读取密钥：双采样一致性校验后返回 KeyResult；
// 调用方：DecodeCurrentValue() 的 key 获取流程。
inline position_20261105::KeyResult ReadPackedKey(const dfposition::Reader &read,
                                               Address context) {
  using namespace position_20261105;
  KeyResult result;
  auto load = [&](Address a, void *p, std::size_t n) {
    result.fault_address = a;
    if (!KeyPointer(a, n)) {
      result.status = KeyStatus::InvalidPointer;
      return false;
    }
    if (!read(a, p, n)) {
      result.status = KeyStatus::ReadFailed;
      return false;
    }
    return true;
  };
  if (!KeyPointer(context, 0x1c)) {
    result.status = KeyStatus::InvalidPointer;
    result.fault_address = context;
    return result;
  }
  std::array<std::uint8_t, 12> header{};
  if (!load(context + 0x10, header.data(), header.size()))
    return result;
  Address node = 0;
  std::memcpy(&node, header.data(), 8);
  std::memcpy(&result.count, header.data() + 8, 4);
  if (result.count > 4096) {
    result.status = KeyStatus::CountLimit;
    return result;
  }
  const auto count = result.count > 1 ? result.count : 1;
  std::uint64_t key = 0;
  // 原函数是 count 有界遍历，即使链表重复节点也不是无限循环。
  for (std::int32_t i = 0; i < count; ++i) {
    result.step = static_cast<std::uint32_t>(i);
    result.observed_pointer = node;
    std::array<std::uint64_t, 2> item{};
    if (!load(node, item.data(), i + 1 < count ? 16 : 8))
      return result;
    key = i == 0 ? item[0]
                 : KeyStep3189410(key, static_cast<std::uint32_t>(item[0]),
                                  static_cast<std::uint32_t>(item[0] >> 32),
                                  static_cast<std::uint32_t>(i));
    node = item[1];
  }
  result.status = KeyStatus::Ok;
  result.key = key;
  result.fault_address = 0;
  return result;
}

// 外部快照解码器：在 2.5 秒预算内轮询 bank
// 快照帧，校验后端绑定、代际与引用计数， 解析出 RootComponent 16
// 字节位置块。调用方：DecodeRootPosition()。
class ExternalSnapshotDecoder {
  struct Sample {
    bool valid = false, confirmed = false;
    Address context = 0, table = 0;
    std::uint32_t generation = 0;
    std::uint64_t key = 0;
    bool matches(Address c, Address t, std::uint32_t g) const {
      return valid && context == c && table == t && generation == g;
    }
  };
  std::array<Sample, 8> samples_{};
  dfposition::Reader reader_;
  Address base_;
  const position_shadow::ShadowContext *shadow_ = nullptr;

  static bool Finite(const dfposition::Block &b) {
    const auto xyz = b.xyz();
    return std::isfinite(xyz[0]) && std::isfinite(xyz[1]) &&
           std::isfinite(xyz[2]);
  }
  bool Backend(Watch &w) const {
    Address object = 0, vtable = 0, method = 0;
    if (!w.get(base_ + position_current::BackendGlobalRva, object) ||
        object != base_ + position_current::ExpectedBackendRva ||
        !w.get(object, vtable) || !w.get(vtable + 0x30, method) ||
        method != base_ + position_current::BackendCoreRva)
      return false;
    // The validated backend vtable lives in the module image and is stable for
    // the session. Pin its block after validation; Watch::stable() still
    // re-reads it live on every attempt via invalidateAll().
    if (reader_.pin && vtable)
      reader_.pin(vtable);
    return true;
  }

 public:
  ExternalSnapshotDecoder(dfposition::Reader reader, Address base,
                          const position_shadow::ShadowContext *shadow = nullptr)
      : reader_(std::move(reader)), base_(base), shadow_(shadow) {}

  // Decode 入口：先校验 root/base，读取 root+0x240 handler，按 h[3] 分支选择
  // direct-index / bank 快照 / 双采样密钥路径；被 DecodeRootPosition() 调用。
  // `already_invalidated` lets PositionReader reuse the root block it just read
  // for the handler check on the first attempt instead of dropping and re-reading it.
  Result Decode(Address root, std::uint32_t max_attempts = 4096,
                bool already_invalidated = false) {
    Result r;
    if (!Ptr(root) || (root & 7) || root > 0x7FFFFFFFFFFFULL - 0x244 ||
        !Ptr(base_) ||
        base_ > 0x7FFFFFFFFFFFULL - (position_current::TlsIndexRva + 8)) {
      r.reason = "invalid root/module";
      return r;
    }
    const auto deadline =
        std::chrono::steady_clock::now() + std::chrono::milliseconds(2500);
    for (std::uint32_t attempt = 0; attempt < max_attempts; ++attempt) {
      r.sample_attempts = attempt + 1;
      if (attempt && std::chrono::steady_clock::now() > deadline)
        break;
      // Each retry must re-read live memory. The session reader's 1 KiB block
      // cache otherwise serves the previous attempt's snapshot (e.g. a stale
      // "frame being replaced" references counter) and burns retries.
      if (attempt != 0 || !already_invalidated) {
        if (reader_.invalidate) reader_.invalidate();
      }
      Watch w{reader_, {}};
      w.items.reserve(24);
      std::array<std::uint8_t, 4> h{};
      if (!w.bytes(root + 0x240, h.data(), h.size())) {
        r.reason = "handler unreadable";
        return r;
      }
      const unsigned index = h[0] | (unsigned(h[1]) << 8);
      if (!h[2] || index == 0xffff) {
        r.reason = "handler left encrypted branch";
        return r;
      }
      if (!Backend(w)) {
        r.reason = "unrecognized backend binding";
        return r;
      }
      position_20261105::Block input{};
      if (!(h[3] & 1)) {
        // +317B6EC: 非动态 handler 使用 index 本身作为 key 和 aux，仍然解密。
        if (!w.bytes(root + 0x220, input.data(), 16)) {
          r.reason = "input unreadable";
          return r;
        }
        const auto output =
            position_20261105::DecodeBackend3187660(input, index, index);
        if (!w.stable()) {
          r.reason = "direct input changed";
          continue;
        }
        std::memcpy(r.value.bytes.data(), output.data(), 16);
        if (!Finite(r.value)) {
          r.reason = "non-finite direct position";
          return r;
        }
        r.ok = true;
        r.transformed = true;
        r.reason = "direct-index";
        return r;
      }
      const unsigned bi = index >> 13, selector = (h[3] >> 3) & 1;
      const Address bank =
          base_ + position_current::BankBaseRva + position_current::BankStride * bi;
      if (reader_.chainPrefetch) {
        std::array<dfposition::ReadChain, 7> chains{};
        std::size_t chainCount = 0;
        if (bi != 6) {
          chains[chainCount++] = ChainRead0(
              bank + position_current::BankCallbackFlagOffset, 1);
        }
        chains[chainCount++] =
            ChainRead0(bank + position_current::FrameGenerationOffset, 4);
        const Address metaSlot =
            bank + position_current::MetadataTablesOffset + 0x18ULL * selector;
        const std::int32_t metadataParent =
            static_cast<std::int32_t>(chainCount);
        chains[chainCount++] = ChainRead1(metaSlot, 0, 0, 0);
        chains[chainCount++] = ChainChild0(
            metadataParent,
            static_cast<std::int64_t>(0x28ULL * (index & 0xfff)), 0x28);
        const Address getterSlot =
            base_ + position_current::SnapshotAccessorSlotRva;
        // Resolves the data-getter pointer and reads its 4-byte code; the raw
        // pointer value at getterSlot is cached from the resolved address.
        chains[chainCount++] = ChainRead1(getterSlot, 0, 0, 4);
        reader_.chainPrefetch(chains.data(), chainCount);
      }
      std::uint8_t bank_flag = 0;
      if (bi != 6) {
        if (!w.get(bank + position_current::BankCallbackFlagOffset, bank_flag)) {
          r.reason = "bank callback flag unreadable";
          return r;
        }
      }
      Address data_getter = 0;
      std::array<std::uint8_t, 4> getter_code{};
      if (!w.get(base_ + position_current::SnapshotAccessorSlotRva, data_getter) ||
          !w.bytes(data_getter, getter_code.data(), getter_code.size()) ||
          getter_code != std::array<std::uint8_t, 4>{0x48, 0x8b, 0x01, 0xc3}) {
        r.reason = "unrecognized snapshot data getter";
        return r;
      }
      std::uint32_t generation = 0;
      if (!w.get(bank + position_current::FrameGenerationOffset, generation)) {
        r.reason = "generation unreadable";
        return r;
      }
      const Address frame = bank + position_current::FrameBaseOffset +
                            position_current::FrameStride * (generation & 3);
      if (reader_.chainPrefetch) {
        std::array<dfposition::ReadChain, 6> chains{};
        std::size_t chainCount = 0;
        // One span covers frame references (+0), table (+8), context (+0x28)
        // and the +0x3c flag; the frame slot is 0x40 bytes wide.
        chains[chainCount++] = ChainRead0(frame, 0x3d);
        // Resolve the snapshot table pointer once and fan out to the entry.
        const std::int32_t tableParent = static_cast<std::int32_t>(chainCount);
        chains[chainCount++] = ChainRead1(frame + 8, 0, 0, 0);
        chains[chainCount++] = ChainChild0(
            tableParent,
            static_cast<std::int64_t>(0x10ULL * (index & 0xfff)), 16);
        // Parent resolves `context` and reads the context block including the
        // vtable, packed-key node pointer (+0x10) and count (+0x18).
        const std::int32_t contextParent =
            static_cast<std::int32_t>(chainCount);
        chains[chainCount++] = ChainRead1(frame + 0x28, 0, 0, 0x30);
        // Children start at context; shared prefix frame+0x28 -> context is
        // traversed only once instead of once per chain.
        chains[chainCount++] = ChainChild1(contextParent, 0, 8, 8);
        chains[chainCount++] = ChainChild1(contextParent, 0x10, 0, 16);
        reader_.chainPrefetch(chains.data(), chainCount);
      }
      std::int32_t references = -1;
      // 引用计数只判断是否处于可读状态，不把其他线程增减引用误认为内容变化。
      if (!reader_(frame, &references, 4) || references < 0) {
        r.reason = "frame being replaced";
        continue;
      }
      Address table = 0, context = 0;
      std::uint8_t one = 0;
      if (!w.get(frame + 8, table) || !Ptr(table) ||
          !w.get(frame + 0x28, context) || !w.get(frame + 0x3c, one)) {
        r.reason = "frame unreadable";
        continue;
      }
      const Address entry_address = table + 0x10ULL * (index & 0xfff);
      Address metadata = 0;
      const bool metadata_ptr_ok =
          w.get(bank + position_current::MetadataTablesOffset + 0x18ULL * selector,
                metadata) && Ptr(metadata);
      // The entry, metadata record and context block are independent live
      // reads. Fetch them in one scatter batch instead of three round trips;
      // Watch still re-reads every watched byte in stable() for ABA checking.
      if (reader_.prefetch) {
        std::array<dfposition::ReadSpan, 3> spans{};
        std::size_t span_count = 0;
        spans[span_count++] = dfposition::ReadSpan{entry_address, 16};
        if (metadata_ptr_ok)
          spans[span_count++] = dfposition::ReadSpan{
              metadata + 0x28ULL * (index & 0xfff), 0x28};
        if (Ptr(context))
          spans[span_count++] = dfposition::ReadSpan{context, 8};
        if (span_count)
          reader_.prefetch(spans.data(), span_count);
      }
      std::array<std::uint8_t, 16> entry{};
      if (!w.bytes(entry_address, entry.data(), entry.size())) {
        r.reason = "snapshot entry unreadable";
        continue;
      }
      if (!entry[8]) {
        // +317E2FA / +317E460 的原样返回分支，不能计为成功执行了坐标解密。
        if (!w.bytes(root + 0x220, input.data(), 16)) {
          r.reason = "input unreadable";
          continue;
        }
        if (!w.stable() || !reader_(frame, &references, 4) || references < 0) {
          r.reason = "inactive snapshot changed";
          continue;
        }
        std::memcpy(r.value.bytes.data(), input.data(), 16);
        if (!Finite(r.value)) {
          r.reason = "inactive snapshot is not a finite position";
          return r;
        }
        r.ok = true;
        r.reason = "snapshot-inactive (unchanged)";
        return r;
      }
      // MOVLPD 只替换低 8 字节；Z 和第 4 个 float 仍取 Root 当前的高 8 字节。
      std::memcpy(input.data(), entry.data(), 8);
      if (!w.bytes(root + 0x228, input.data() + 8, 8)) {
        r.reason = "position high half unreadable";
        continue;
      }
      std::array<std::uint8_t, 0x28> record{};
      if (!metadata_ptr_ok ||
          !w.bytes(metadata + 0x28ULL * (index & 0xfff), record.data(),
                   record.size())) {
        r.reason = "metadata unreadable";
        continue;
      }
      Address source = 0, descriptor = 0;
      std::uint16_t size = 0;
      std::memcpy(&source, record.data(), 8);
      std::memcpy(&size, record.data() + 8, 2);
      std::memcpy(&descriptor, record.data() + 0x18, 8);
      if (source != root + 0x220 || descriptor != root + 0x240) {
        r.reason = "metadata entry does not belong to this RootComponent";
        continue;
      }

      enum class AceGateStatus { Handled, Retry, Blocked };
      const auto handle_ace_route =
          [&](const char *fallback_reason) -> AceGateStatus {
        std::array<std::uint8_t, 16> out_bytes{};
        bool transformed = false;
        const char *reason = fallback_reason;
        std::memcpy(&r.shadow_category, record.data() + 0x10,
                    sizeof(r.shadow_category));
        if (shadow_ && shadow_->valid)
          r.shadow_slot = shadow_->LookupCategorySlot(r.shadow_category);
        if (record[0x0D] == 0) {
          out_bytes = input;
          reason = "ace-shadow-snapshot-record0d-inactive";
        } else if (shadow_) {
          // Shadow map / slot reads are raw reader_ reads (not Watch items);
          // drop cached blocks first so they observe the same live state as
          // the subsequent stable() check.
          if (reader_.invalidate) reader_.invalidate();
          if (!shadow_->TryHandleCallback(reader_, record, input, out_bytes,
                                          transformed, reason,
                                          &r.shadow_category, &r.shadow_slot)) {
            r.reason = reason;
            return AceGateStatus::Blocked;
          }
        } else {
          r.reason = fallback_reason;
          return AceGateStatus::Blocked;
        }
        if (!w.stable() || !reader_(frame, &references, 4) || references < 0) {
          r.reason = "snapshot changed during capture";
          return AceGateStatus::Retry;
        }
        std::memcpy(r.value.bytes.data(), out_bytes.data(), 16);
        if (!Finite(r.value)) {
          r.reason = transformed ? "non-finite decoded position"
                                 : "inactive snapshot is not a finite position";
          return transformed ? AceGateStatus::Retry : AceGateStatus::Blocked;
        }
        r.ok = true;
        r.transformed = transformed;
        r.reason = reason;
        r.error_address = 0;
        r.key_step = 0;
        r.generation = generation;
        r.context = context;
        r.source_input = input;
        r.aux = (std::uint64_t(size) << 48) | descriptor;
        return AceGateStatus::Handled;
      };

      if (bi != 6 && bank_flag != 0) {
        const auto st = handle_ace_route(
            "ace shadow callback route unsupported (bank+0x1F0!=0)");
        if (st == AceGateStatus::Retry)
          continue;
        return r;
      }
      if (bi == 6 && record[0x14] == 3) {
        const auto st = handle_ace_route(
            "ace shadow callback route unsupported (bank6 type==3)");
        if (st == AceGateStatus::Retry)
          continue;
        return r;
      }
      if (one) {
        const auto st = handle_ace_route(
            "ace shadow callback route unsupported (frame+0x3C!=0)");
        if (st == AceGateStatus::Retry)
          continue;
        return r;
      }
      Address vtable = 0, key_getter = 0;
      if (!Ptr(context) || !w.get(context, vtable) || !Ptr(vtable) ||
          !w.get(vtable + 8, key_getter) || !Ptr(key_getter)) {
        r.reason = "unrecognized key getter";
        continue;
      }
      auto &saved = samples_[bi];
      if (!saved.matches(context, table, generation))
        saved = Sample{};
      std::uint64_t key = 0;
      const bool keyAlreadyConfirmed = saved.valid && saved.confirmed;
      if (keyAlreadyConfirmed) {
        key = saved.key;
      } else {
        // Sample 1 reads the chain2-prefetched context/key-node spans (or
        // falls back to the normal cached reader when chains are unavailable).
        const auto first = ReadPackedKey(reader_, context);
        if (!first) {
          r.reason = position_20261105::KeyStatusName(first.status);
          r.key_step = first.step;
          r.error_address = first.fault_address;
          continue;
        }
        // Sample 2 must be a fresh live re-read. Do it in the same attempt
        // instead of discarding the snapshot and repeating every request.
        if (reader_.invalidate) reader_.invalidate();
        PrefetchPackedKey(reader_, context);
        const auto second = ReadPackedKey(reader_, context);
        if (!second || first.key != second.key || first.count != second.count) {
          r.reason = "snapshot key samples differ";
          continue;
        }
        key = first.key;
      }
      // 避免把 generic 快照的 key==1 ACE 回调分支当作 fast backend 算术。
      if (key == 1) {
        const auto st =
            handle_ace_route("ace shadow callback route unsupported (key==1)");
        if (st == AceGateStatus::Retry)
          continue;
        return r;
      }
      if (!w.stable() || !reader_(frame, &references, 4) || references < 0) {
        r.reason = "snapshot changed during capture";
        continue;
      }
      if (!keyAlreadyConfirmed)
        saved = Sample{true, true, context, table, generation, key};
      const auto output = position_20261105::DecodeBackend3187660(
          input, key, (std::uint64_t(size) << 48) | descriptor);
      std::memcpy(r.value.bytes.data(), output.data(), 16);
      if (!Finite(r.value)) {
        saved = Sample{};
        r.reason = "non-finite decoded position";
        continue;
      }
      r.sample_attempts = attempt + (keyAlreadyConfirmed ? 1u : 2u);
      r.ok = true;
      r.transformed = true;
      r.reason = "snapshot-key-double-sampled";
      r.error_address = 0;
      r.key_step = 0;
      r.generation = generation;
      r.context = context;
      r.key = key;
      r.source_input = input;
      r.aux = (std::uint64_t(size) << 48) | descriptor;
      return r;
    }
    return r;
  }
};
}  // namespace position_new
