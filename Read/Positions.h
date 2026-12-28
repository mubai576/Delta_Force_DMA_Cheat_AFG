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

template <typename Validator>
inline std::uint64_t ResolveProtectedPointer(std::uint64_t raw, Validator&& valid) {
    constexpr std::uint64_t kMask = 0xFFFFFFFFFFULL;
    const auto ptr_ok = [](std::uint64_t c) {
        return c >= 0x10000ULL && c <= 0x7FFFFFFFFFFFULL && (c & 7) == 0;
    };
    const auto low = raw & kMask;
    if (low && ptr_ok(low) && valid(low)) return low;
    const auto key = ProtectedPointerKey();
    const auto decoded = (low ^ key) & kMask;
    if (decoded != low && ptr_ok(decoded) && valid(decoded)) return decoded;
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

