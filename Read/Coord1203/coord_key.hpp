#pragma once
#include <cstddef>
#include <cstdint>
#include <chrono>
#include <unordered_set>

// Exact arithmetic from +3189478..+31894B2 on a STABLE chain.
// The full getter also publishes a TLS guard; this read-only helper cannot do
// that and must not be described as a concurrency-safe replacement.
namespace coord_20261105 {
inline std::uint64_t RotateRight64(std::uint64_t value, unsigned count) {
    count &= 63u;
    return count ? (value >> count) | (value << (64u - count)) : value;
}
inline std::uint64_t KeyStep3189410(std::uint64_t key, std::uint32_t a,
                                  std::uint32_t b, std::uint32_t index) {
    // EDX/EAX writes zero-extend: neither a nor b is sign-extended to 64 bits.
    return RotateRight64(key ^ std::uint64_t(b), (a + index) & 63u)
           - std::uint64_t(a);
}
enum class KeyStatus {
    Ok, ReadFailed, InvalidPointer, CountLimit, Cycle, CountChanged
};
inline const char* KeyStatusName(KeyStatus status) {
    switch (status) {
    case KeyStatus::Ok: return "ok";
    case KeyStatus::ReadFailed: return "read_failed";
    case KeyStatus::InvalidPointer: return "invalid_pointer";
    case KeyStatus::CountLimit: return "count_limit";
    case KeyStatus::Cycle: return "cycle";
    case KeyStatus::CountChanged: return "count_changed";
    }
    return "unknown";
}
struct KeyResult {
    KeyStatus status = KeyStatus::ReadFailed;
    std::uint64_t key = 0; // never publish a partial key on failure
    std::uint64_t fault_address = 0;
    std::uint64_t observed_pointer = 0;
    std::int32_t count = 0;
    std::uint32_t step = 0;
    explicit operator bool() const { return status == KeyStatus::Ok; }
};
inline bool KeyPointer(std::uint64_t address, std::size_t bytes = 1) {
    constexpr std::uint64_t max = 0x7FFFFFFFFFFFULL;
    return bytes && address >= 0x10000 && address <= max && bytes - 1 <= max - address;
}
// read(address, output, size) returns true only for a complete read. In the
// external decoder it is wrapped by Watch, so every successful read is rechecked.
// Safety policy (not original getter behavior): cap the node count and reject
// cycles/count changes instead of attempting a potentially unbounded/bad chain.
template<class Read>
inline KeyResult ReadKey3189410(Read&& read, std::uint64_t context,
                                std::uint32_t max_nodes = 4096) {
    KeyResult result;
    auto load = [&](std::uint64_t address, void* output, std::size_t bytes) {
        result.fault_address = address;
        if (!KeyPointer(address, bytes)) { result.status = KeyStatus::InvalidPointer; return false; }
        if (!read(address, output, bytes)) { result.status = KeyStatus::ReadFailed; return false; }
        return true;
    };
    if (!KeyPointer(context, 0x1C)) {
        result.status = KeyStatus::InvalidPointer; result.fault_address = context; return result;
    }
    std::uint64_t node = 0, key = 0;
    if (!load(context + 0x10, &node, sizeof(node))) return result;
    result.observed_pointer = node;
    // The original ALWAYS reads the first node, including count <= 0.
    if (!load(node, &key, sizeof(key)) ||
        !load(context + 0x18, &result.count, sizeof(result.count))) return result;
    if (result.count > 0 && static_cast<std::uint32_t>(result.count) > max_nodes) {
        result.status = KeyStatus::CountLimit; return result;
    }
    std::unordered_set<std::uint64_t> visited{node};
    for (std::int32_t i = 1; i < result.count; ++i) {
        result.step = static_cast<std::uint32_t>(i);
        std::uint64_t next = 0;
        std::uint32_t a = 0, b = 0;
        if (!KeyPointer(node, 16)) { result.status = KeyStatus::InvalidPointer; result.fault_address = node; return result; }
        if (!load(node + 8, &next, sizeof(next))) return result;
        result.observed_pointer = next;
        if (!KeyPointer(next, 8)) { result.status = KeyStatus::InvalidPointer; result.fault_address = next; return result; }
        if (!visited.insert(next).second) { result.status = KeyStatus::Cycle; result.fault_address = next; return result; }
        if (!load(next, &a, sizeof(a)) || !load(next + 4, &b, sizeof(b))) return result;
        key = KeyStep3189410(key, a, b, static_cast<std::uint32_t>(i));
        node = next;
        // CMP at +31894AE rereads the signed count each iteration. For our
        // bounded read-only candidate, reject a change rather than chase it.
        std::int32_t current_count = 0;
        if (!load(context + 0x18, &current_count, sizeof(current_count))) return result;
        if (current_count != result.count) { result.status = KeyStatus::CountChanged; return result; }
    }
    result.key = key; result.status = KeyStatus::Ok; result.fault_address = 0;
    return result;
}

// 全局解密上下文 key 缓存：
// 实测 key 链固定 25 节点、context 恒为同一地址，key 与世界/帧无关。
// 每角色重走整条链(双采样~50读)+DecodeSnapshot 失败重试会让单次解码飙到数百读。
// 按 context 缓存已确认的 key，短 TTL(ms) 内直接复用，跳过链遍历。
struct KeyCacheEntry { std::uint64_t key=0; std::int32_t count=0; std::uint64_t expireMs=0; bool valid=false; };
inline KeyCacheEntry& KeyCacheSlot(std::uint64_t context, int channel) {
    // 两条 key 算法(ReadKey3189410 与 ReadPackedKey)可能得到不同值，必须分槽，绝不能混用。
    static KeyCacheEntry slots[2];
    static std::uint64_t slotCtx[2] = {0,0};
    if (channel < 0 || channel > 1) channel = 0;
    if (slotCtx[channel] != context) { slots[channel] = KeyCacheEntry{}; slotCtx[channel] = context; }
    return slots[channel];
}
inline std::uint64_t KeyCacheNowMs() {
    return (std::uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}
inline bool KeyCacheGet(std::uint64_t context, std::uint64_t& key, std::int32_t& count, int channel = 0, std::uint64_t ttlMs = 250) {
    auto& e = KeyCacheSlot(context, channel);
    if (!e.valid || e.key == 0) return false;
    if (KeyCacheNowMs() > e.expireMs) { e.valid = false; return false; }
    key = e.key; count = e.count; return true;
}
inline void KeyCachePut(std::uint64_t context, std::uint64_t key, std::int32_t count, int channel = 0, std::uint64_t ttlMs = 250) {
    if (key == 0) return;
    auto& e = KeyCacheSlot(context, channel);
    e.key = key; e.count = count; e.valid = true; e.expireMs = KeyCacheNowMs() + ttlMs;
}
inline void KeyCacheInvalidate() {}
} // namespace coord_20261105
