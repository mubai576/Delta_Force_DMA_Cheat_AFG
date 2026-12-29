#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
struct FVector;

// 位置读取门面：统一处理构建版本判定、世界原点、受保护指针解析、
// 位置缓存以及捕获/本地解密回退，向上层返回相对或绝对位置。
namespace GamePositions {
// Runs one logical position decode per task on a single OS thread. Each task
// can suspend at memory reads; the scheduler submits compatible reads from all
// runnable tasks as one global scattered-chain wave.
void RunCooperativePositionDecode(
    std::size_t taskCount,
    const std::function<void(std::size_t)>& runTask);

bool CurrentBuild();
void SetWorld(std::uint64_t world);
// 坐标密钥门控：仅在稳定确认的对局或允许的兼容构建下启动 ACE/捕获探测。
void SetKeyAcquisitionAllowed(bool allowed);
bool KeyAcquisitionAllowed();
// RepMovement.Location 是绝对世界坐标；AFG 的相机/旧字段使用
// Mapinfo.MapX/MapY/MapZ 为原点的相对坐标。读取到 Mapinfo 后写入这里。
void SetWorldOrigin(float x, float y, float z);
void ResetWorldOrigin();
bool WorldOrigin(float& x, float& y);
bool WorldOrigin(float& x, float& y, float& z);
std::uint64_t RootComponent(std::uint64_t actor);
std::uint64_t ResolveRootComponent(std::uint64_t actor, std::uint64_t raw);
// 当前对局动态派生的 40 位保护指针 XOR 密钥；GameState/角色组件指针共用。
std::uint64_t ProtectedPointerKey();
void InvalidateProtectedPointerKey();

// 密钥查询策略：只有稳定对局允许重新发现密钥；大厅/靶场和未确认世界只能
// 使用当前世界已缓存的密钥或版本内置回退值，避免在轻量场景启动重量级扫描。
enum class ProtectedPointerKeyLookup : std::uint8_t {
    Cached = 0,
    Discover,
    Fallback,
};

inline ProtectedPointerKeyLookup DecideProtectedPointerKeyLookup(
    bool worldKnown,
    bool cacheMatchesWorld,
    bool acquisitionAllowed) noexcept {
    if (!worldKnown) return ProtectedPointerKeyLookup::Fallback;
    if (cacheMatchesWorld) return ProtectedPointerKeyLookup::Cached;
    return acquisitionAllowed ? ProtectedPointerKeyLookup::Discover
                              : ProtectedPointerKeyLookup::Fallback;
}

// 校验器结果：Invalid 表示内存可读但结构/内容不匹配，ReadFailed 表示
// 校验所需的读取本身失败。后者不能触发 XOR 密钥探测，否则一次瞬时传输
// 失败就会把明文链路误判成受保护指针并启动重量级密钥回退。
enum class PointerCheck : std::uint8_t {
    Invalid = 0,
    Valid,
    ReadFailed,
};

namespace pointer_check_detail {
inline PointerCheck Normalize(PointerCheck value) noexcept { return value; }
inline PointerCheck Normalize(bool value) noexcept {
    return value ? PointerCheck::Valid : PointerCheck::Invalid;
}
}  // namespace pointer_check_detail

template <typename Validator>
inline std::uint64_t ResolveProtectedPointer(std::uint64_t raw, Validator&& valid) {
    constexpr std::uint64_t kMask = 0xFFFFFFFFFFULL;
    const auto ptr_ok = [](std::uint64_t c) {
        return c >= 0x10000ULL && c <= 0x7FFFFFFFFFFFULL && (c & 7) == 0;
    };
    const auto low = raw & kMask;
    if (!low) return 0;
    if (ptr_ok(low)) {
        const PointerCheck state =
            pointer_check_detail::Normalize(valid(low));
        if (state == PointerCheck::Valid) return low;
        if (state == PointerCheck::ReadFailed) return 0;
    }
    const auto key = ProtectedPointerKey();
    const auto decoded = (low ^ key) & kMask;
    if (decoded != low && ptr_ok(decoded)) {
        const PointerCheck state =
            pointer_check_detail::Normalize(valid(decoded));
        if (state == PointerCheck::Valid) return decoded;
    }
    return 0;
}
bool ReadComponent(std::uint64_t component, FVector& position);
// Mesh ComponentToWorld variant: also accepts a decoded Z when TenProtect
// zeroes X/Y (returns position with X/Y == 0 and valid Z).
bool ReadMeshComponent(std::uint64_t component, FVector& position);
bool ReadRepMovementLocation(std::uint64_t actor, FVector& position);
bool ReadReplicatedLocation(std::uint64_t actor, FVector& position);
bool ReadMeshBounds(std::uint64_t component, FVector& position);
bool ReadActor(std::uint64_t actor, FVector& position, int legacy_delta=0);
// 实际解密状态：0=未知 1=明文(未加密) 2=加密
int PositionEncryptionState();
}

