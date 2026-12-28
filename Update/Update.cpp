#include <unordered_map>
#include "Update.h"
#include "../Function/Function.h"
#include "../Function/Logger.h"
#include "../Read/Positions.h"
#include "../Read/PositionReader.hpp"
#include "../Game/Offsets.h"
#include "../Memory/AtkChain.h"
#include "ArmorArrayLayout.h"
#include <condition_variable>
#include <thread>

// Update 模块把“对象发现”之后的地址转换为当前帧领域对象。
// 这里保留旧的批量/分散读取、坐标解密和防闪烁缓存；新采集链路应逐步用
// Game/Readers 与 Acquisition/Pipelines 取代本文件中的内存访问细节。

// SJZSDK1206: ArmorInfo 布局来自 Struct.cpp —— ItemID@0x08、ArmorHP@0x18、元素大小 0x88
static constexpr uintptr_t kArmorInfoType = 0x00;   // EEquipmentType: Helmet=1, BreastPlate=5
static constexpr uintptr_t kArmorInfoItemID = 0x08;
static constexpr uintptr_t kArmorInfoArmorHP = 0x18;
static constexpr uintptr_t kArmorInfoLevel = 0x80;
static constexpr uintptr_t kArmorInfoSize = 0x88;

// 兼容 TArray 元素为 ArmorInfo* 的旧布局：类型不对且 id 像指针时，解引用后再读 ArmorInfo。
static void ResolveArmorSlot(uint8_t& type, uint64_t& id, float& hp, uint8_t& level) {
    if (type == 1 || type == 5) return;
    if (id <= 0x100000000000ULL) return;
    uintptr_t ptr = (uintptr_t)id;
    uint8_t t = mem::ReadEx<uint8_t>(ptr + kArmorInfoType);
    if (t != 1 && t != 5) return;
    type = t;
    id = mem::ReadEx<uint64_t>(ptr + kArmorInfoItemID);
    hp = mem::ReadEx<float>(ptr + kArmorInfoArmorHP);
    level = mem::ReadEx<uint8_t>(ptr + kArmorInfoLevel);
}

struct ArmorStats {
    int helmetLevel = 0;
    int bodyLevel = 0;
    float helmetHp = 0.0f;
    float bodyHp = 0.0f;
    int helmetType = 0;
    int bodyType = 0;
};

struct ArmorSlotFields {
    uint64_t id = 0;
    float hp = 0.0f;
    uint8_t type = 0;
    uint8_t level = 0;
};

struct EquipmentDurabilityFields {
    uint64_t itemId = 0;
    float durability = 0.0f;
};

static ArmorStats ResolveArmorStats(int count, const ArmorSlotFields* slots,
                                    float bodyArmorAttr, float helmetArmorAttr) {
    ArmorStats result{};
    count = armor_data::ValidInfoCount(count);
    uint64_t bodyId = 0, helmetId = 0;
    float bodyHp = 0.0f, helmetHp = 0.0f;
    bool hasBody = false, hasHelmet = false;

    if (slots) {
        for (int index = 0; index < count; ++index) {
            ArmorSlotFields slot = slots[index];
            ResolveArmorSlot(slot.type, slot.id, slot.hp, slot.level);
            const int helmetLevel = getArmorLevel(slot.id);
            const int bodyLevel = getHelmetLevel(slot.id);
            const bool isHelmet = slot.type == 1 ||
                (slot.type != 5 && helmetLevel > 0 && bodyLevel == 0);
            const bool isBody = slot.type == 5 ||
                (slot.type != 1 && bodyLevel > 0 && helmetLevel == 0);

            if (isHelmet && !hasHelmet) {
                helmetId = slot.id;
                helmetHp = slot.hp;
                result.helmetLevel = helmetLevel ? helmetLevel : slot.level;
                hasHelmet = true;
            } else if (isBody && !hasBody) {
                bodyId = slot.id;
                bodyHp = slot.hp;
                result.bodyLevel = bodyLevel ? bodyLevel : slot.level;
                hasBody = true;
            }
        }
    }

    // Legacy two-element arrays omitted EquipmentType and used body, then helmet.
    if (!hasBody && !hasHelmet && count == 2 && slots) {
        bodyId = slots[0].id;
        bodyHp = slots[0].hp;
        result.bodyLevel = slots[0].level;
        helmetId = slots[1].id;
        helmetHp = slots[1].hp;
        result.helmetLevel = slots[1].level;
        hasBody = bodyId != 0;
        hasHelmet = helmetId != 0;
    }

    if (bodyHp <= 0.0f && bodyArmorAttr > 0.0f) bodyHp = bodyArmorAttr;
    if (helmetHp <= 0.0f && helmetArmorAttr > 0.0f) helmetHp = helmetArmorAttr;
    if (!hasBody && bodyArmorAttr > 0.0f) {
        bodyHp = bodyArmorAttr;
        hasBody = true;
    }
    if (!hasHelmet && helmetArmorAttr > 0.0f) {
        helmetHp = helmetArmorAttr;
        hasHelmet = true;
    }

    if (!result.helmetLevel) result.helmetLevel = getArmorLevel(helmetId);
    if (!result.bodyLevel) result.bodyLevel = getHelmetLevel(bodyId);
    result.helmetHp = helmetHp;
    result.bodyHp = bodyHp;
    result.helmetType = hasHelmet || result.helmetLevel ? 1 : 0;
    result.bodyType = hasBody || result.bodyLevel ? 5 : 0;
    return result;
}

static void PreferEquipmentSlot(ArmorStats& armor, const EquipmentDurabilityFields& slot, bool helmet) {
    // 同一装备可能同时出现在专用槽位和通用耐久数组；这里以有效条目覆盖，
    // 过滤非有限和负耐久，避免坏读覆盖已有护甲值。
    if (!slot.itemId || !std::isfinite(slot.durability) || slot.durability < 0.0f) return;
    if (helmet) {
        armor.helmetType = 1;
        armor.helmetHp = slot.durability;
        const int level = getArmorLevel(slot.itemId);
        if (level) armor.helmetLevel = level;
    } else {
        armor.bodyType = 5;
        armor.bodyHp = slot.durability;
        const int level = getHelmetLevel(slot.itemId);
        if (level) armor.bodyLevel = level;
    }
}

// [血量/存活持久缓存] Character 每帧重建且 LOD(SkipDecode) 帧不读血量 -> CurHealth 默认0 -> 血条空闪。
// 用 Objaddr 持久化上次有效值：SkipDecode 分支恢复，正常分支更新。
static std::unordered_map<uint64_t, float> g_healthCache;
static std::unordered_map<uint64_t, float> g_aliveCache;
static std::unordered_map<uint64_t, float> g_deathCache;
struct SlowCharacterCache {
    float MaxHealth = 0.0f;
    int equipType[2] = {};
    int equipLevel[2] = {};
    float armorHP[2] = {};
    std::string playerName;
    ULONGLONG last = 0;
};
static std::unordered_map<uint64_t, SlowCharacterCache> g_slowCharCache;
static constexpr ULONGLONG kSlowCharacterRefreshMs = 200; // 5 Hz

static std::mutex g_charCacheMutex;
static constexpr size_t kCharCacheMaxEntries = 8192;

// ATK remote QUIC batches at most 64 scatter items per request. Packing
// adjacent fields inside the same component into one contiguous block turns
// 11 items per real player (and 7 per AI) into 3-5 items, cutting the number of
// round trips per ScatterData iteration.
struct ScatterBlockLayout {
    uint64_t base = 0;
    size_t size = 0;
    bool valid = false;
};

static ScatterBlockLayout ComputeScatterBlockLayout(const std::pair<uint64_t, size_t>* fields,
                                                    size_t count, size_t maxSpan) {
    ScatterBlockLayout out;
    if (!fields || !count) return out;
    uint64_t lo = UINT64_MAX, hi = 0;
    for (size_t i = 0; i < count; ++i) {
        const uint64_t off = fields[i].first;
        const size_t len = fields[i].second;
        if (!off || !len || off > UINT64_MAX - len) return out;
        const uint64_t end = off + len;
        if (off < lo) lo = off;
        if (end > hi) hi = end;
    }
    if (hi <= lo || hi - lo > maxSpan) return out;
    out.base = lo;
    out.size = static_cast<size_t>(hi - lo);
    out.valid = true;
    return out;
}

static ScatterBlockLayout SkeletalFieldBlockLayout() {
    const uint64_t bone = static_cast<uint64_t>(Off.BoneArray);
    const std::pair<uint64_t, size_t> fields[] = {
        { static_cast<uint64_t>(Off.FActor), sizeof(FTransform) },
        { static_cast<uint64_t>(Off.LastRenderTimeOnScreen), sizeof(float) },
        { static_cast<uint64_t>(Off.LastSubmitTime), sizeof(float) },
        { bone, sizeof(uint64_t) },
        { bone + 0x10, sizeof(uint64_t) },
    };
    return ComputeScatterBlockLayout(fields, sizeof(fields) / sizeof(fields[0]), 1600);
}

static ScatterBlockLayout HealthFieldBlockLayout() {
    const std::pair<uint64_t, size_t> fields[] = {
        { static_cast<uint64_t>(Off.Health), sizeof(float) },
        { static_cast<uint64_t>(Off.ImpendingDeathHealth), sizeof(float) },
        { static_cast<uint64_t>(Off.IsAlive), sizeof(float) },
    };
    return ComputeScatterBlockLayout(fields, sizeof(fields) / sizeof(fields[0]), 512);
}

static bool ExtractScatterBlockField(const std::uint8_t* buf, size_t bufSize, uint64_t blockBase,
                                     uint64_t fieldOff, void* dst, size_t len) {
    if (!buf || fieldOff < blockBase) return false;
    const uint64_t rel = fieldOff - blockBase;
    if (rel > bufSize || len > bufSize - rel) return false;
    std::memcpy(dst, buf + rel, len);
    return true;
}

static bool ScatterRawXfFinite(const FTransform& rawXf) {
    return std::isfinite(rawXf.Rotation.X) && std::isfinite(rawXf.Rotation.Y) &&
           std::isfinite(rawXf.Rotation.Z) && std::isfinite(rawXf.Rotation.W) &&
           std::isfinite(rawXf.Translation.X) && std::isfinite(rawXf.Translation.Y) &&
           std::isfinite(rawXf.Translation.Z) && std::isfinite(rawXf.Scale3D.X) &&
           std::isfinite(rawXf.Scale3D.Y) && std::isfinite(rawXf.Scale3D.Z);
}

static bool ScatterRawXfC2WSane(const FTransform& rawXf) {
    return ScatterRawXfFinite(rawXf) &&
           std::fabs(rawXf.Translation.X) < 1.0e6f &&
           std::fabs(rawXf.Translation.Y) < 1.0e6f &&
           std::fabs(rawXf.Translation.Z) < 5.0e5f &&
           (std::fabs(rawXf.Translation.X) > 1.f || std::fabs(rawXf.Translation.Y) > 1.f);
}

static bool ScatterDecodedMeshFiniteInBounds(const FVector& p) {
    return std::isfinite(p.X) && std::isfinite(p.Y) && std::isfinite(p.Z) &&
           std::fabs(p.X) < 1.0e6f && std::fabs(p.Y) < 1.0e6f &&
           std::fabs(p.Z) < 5.0e5f;
}

static bool ScatterDecodedMeshStrongXY(const FVector& p) {
    return std::fabs(p.X) >= 1.f || std::fabs(p.Y) >= 1.f;
}

// 世界或对局切换时由读取线程清空。分散读取线程同时访问这些缓存，
// 因此必须持有 g_charCacheMutex，不能直接 clear。
static void ClearCharacterCaches() {
    std::lock_guard<std::mutex> lk(g_charCacheMutex);
    g_healthCache.clear();
    g_aliveCache.clear();
    g_deathCache.clear();
    g_slowCharCache.clear();
}

// 2026-12-19 对局：角色组件指针（HealthComp/BlackBoard/CharacterEquip/
// SkeletalMesh/CharacterMovement/HealthSet/CurrentWeapon）统一使用 40 位
// XOR 保护，密钥按对局动态派生（GameState 明/密文样本），需用 outer==Pawn
// 或结构校验选出生效的明文/解码候选。
static uint64_t ResolveOwnedComponent(uint64_t owner, uint64_t raw) {
    return GamePositions::ResolveProtectedPointer(raw, [owner](uint64_t c) {
        if (!mem::IsValidPointer(c) || (c & 7)) return false;
        uint64_t outer = 0;
        if (!mem::Read(c + 0x10, &outer, sizeof(outer))) return false;
        return (outer & 0xFFFFFFFFFFULL) == (owner & 0xFFFFFFFFFFULL);
    });
}

static uint64_t ResolveHealthSetPointer(uint64_t raw) {
    return GamePositions::ResolveProtectedPointer(raw, [](uint64_t c) {
        if (!mem::IsValidPointer(c) || (c & 7)) return false;
        float h = 0.f, mh = 0.f;
        if (!mem::Read(c + Off.Health, &h, sizeof(h)) ||
            !mem::Read(c + Off.MaxHealth, &mh, sizeof(mh))) return false;
        return std::isfinite(h) && std::isfinite(mh) && h >= 0.f && h <= 100000.f &&
               mh > 0.f && mh <= 100000.f;
    });
}

static uint64_t ResolveWeaponPointer(uint64_t raw) {
    return GamePositions::ResolveProtectedPointer(raw, [](uint64_t c) {
        if (!mem::IsValidPointer(c) || (c & 7)) return false;
        uint64_t nodes = 0; uint32_t count = 0;
        if (!mem::Read(c + Off.WeaponPartNodes, &nodes, sizeof(nodes)) ||
            !mem::Read(c + Off.WeaponPartNodes + 8, &count, sizeof(count))) return false;
        if (count > 256u) return false;
        if (count == 0) return true;
        if (!mem::IsValidPointer(nodes) || (nodes & 7)) return false;
        uint64_t id = 0;
        if (!mem::Read(nodes, &id, sizeof(id))) return false;
        return id >= 10000000000ULL && id <= 99999999999ULL;
    });
}

// 2026-12-06 当前版本：TenProtect 会把模拟代理/部分 Mesh 的
// ComponentToWorld 平移 (X,Y) 清零；服务端复制位置在
// AActor::ReplicatedMovement(actor+0x9C).Location(actor+0xB4, EncVector)。
// actor+0x1CD4 只是 LastCrouchLocation，仅作旧字段兜底。
static bool ReadRepMovementLocation(uint64_t actor, FVector& out) {
    if (actor < 0x10000 || actor > 0x7FFFFFFFFFFFULL - 0xC8) return false;
    // AActor::ReplicatedMovement = actor + 0x9C; RepMovement.Location =
    // +0x18 -> actor + 0xB4. EncVector = {X,Y,Z, EncHandler}.
    std::array<uint8_t,16> raw{};
    if (!mem::Read(actor + 0xB4, raw.data(), raw.size())) return false;
    const uint16_t index = uint16_t(raw[12] | (raw[13] << 8));
    const int8_t encrypted = int8_t(raw[14]);
    const bool plain = (index == 0xFFFF) || encrypted == 0;
    std::array<uint8_t,16> decoded{};
    if (plain) {
        decoded = raw;
    } else {
        // 保留旧 backend 的直接 index 路线；如果当前 key 不是 index，
        // 下面的范围校验会拒绝，再走 LastCrouchLocation 兜底。
        position_20261105::Block in{};
        std::memcpy(in.data(), raw.data(), 16);
        const auto out_block = position_20261105::DecodeBackend3187660(in, index, index);
        std::memcpy(decoded.data(), out_block.data(), 16);
    }
    float x,y,z;
    std::memcpy(&x, decoded.data()+0, 4);
    std::memcpy(&y, decoded.data()+4, 4);
    std::memcpy(&z, decoded.data()+8, 4);
    if (fabsf(x) < 1.f && fabsf(y) < 1.f) return false;
    float ox,oy;
    if (!GamePositions::WorldOrigin(ox,oy)) return false;
    x-=ox; y-=oy;
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) return false;
    if (fabsf(x) > 2000000.f || fabsf(y) > 2000000.f || fabsf(z) > 200000.f) return false;
    if (fabsf(x) < 1.f && fabsf(y) < 1.f) return false;
    out = FVector(x, y, z);
    return true;
}

static bool ReadReplicatedLocation(uint64_t actor, FVector& out, int* source = nullptr) {
    // 参考布局：RootComponent(+0x180)；EncTransform 在 +0x210，
    // translation 在 +0x220，EncHandler 在 +0x240。
    // 远端 Pawn 的 X/Y 实测会被清零，因此先取 CharacterMovement 的
    // LastUpdateLocation / 缓存位置，再回退 RepMovement。
    uint64_t cm = mem::ReadEx<uint64_t>(actor + Off.CharacterMovement) & 0xFFFFFFFFFFULL;
    if (cm) {
        std::array<uint8_t, 16> raw{};
        if (mem::Read(cm + Off.CharacterMovementLastUpdate, raw.data(), raw.size())) {
            const uint16_t index = uint16_t(raw[12] | (raw[13] << 8));
            const int8_t encrypted = int8_t(raw[14]);
            std::array<uint8_t, 16> decoded{};
            if (index == 0xFFFF || encrypted == 0) decoded = raw;
            else {
                position_20261105::Block in{};
                std::memcpy(in.data(), raw.data(), 16);
                const auto d = position_20261105::DecodeBackend3187660(in, index, index);
                std::memcpy(decoded.data(), d.data(), 16);
            }
            float x, y, z;
            std::memcpy(&x, decoded.data() + 0, 4);
            std::memcpy(&y, decoded.data() + 4, 4);
            std::memcpy(&z, decoded.data() + 8, 4);
            if (std::isfinite(x) && std::isfinite(y) && std::isfinite(z) &&
                std::fabs(x) < 1.0e6f && std::fabs(y) < 1.0e6f && std::fabs(z) < 5.0e5f &&
                (std::fabs(x) >= 1.f || std::fabs(y) >= 1.f)) {
                out = FVector(x, y, z);
                if (source) *source = 5;
                return true;
            }
        }
        const float x = mem::ReadEx<float>(cm + Off.CharacterMovementLocation);
        const float y = mem::ReadEx<float>(cm + Off.CharacterMovementLocation + 4);
        const float z = mem::ReadEx<float>(cm + Off.CharacterMovementLocation + 8);
        if (std::isfinite(x) && std::isfinite(y) && std::isfinite(z) &&
            std::fabs(x) < 1.0e6f && std::fabs(y) < 1.0e6f && std::fabs(z) < 5.0e5f &&
            (std::fabs(x) >= 1.f || std::fabs(y) >= 1.f)) {
            out = FVector(x, y, z);
            if (source) *source = 4;
            return true;
        }
    }
    if (ReadRepMovementLocation(actor, out)) { if (source) *source = 2; return true; }
    return false;
}

#include <wininet.h>      // WinINet 库的核心头文件
#pragma comment(lib, "wininet.lib")

Offset Off;
菜单开关 开关;
std::mutex DataA;
std::mutex DataAA;
std::mutex DataB;
std::shared_mutex DrawA;
std::shared_mutex DrawB;
std::shared_mutex DrawC;
// 以下锁把发布侧（读取线程）与消费侧（绘制、控制、雷达桥接）隔离开。
// 锁粒度覆盖完整容器或对象批次，而不是单个字段。
std::shared_mutex GameLock;
std::shared_mutex PlayerLock;
std::shared_mutex MapLock;
std::atomic<bool> g_exitRequested{ false };

std::vector<GActor> AFPrt;
std::vector < uint64_t> PackBoxlevel;
std::vector<uintptr_t> ValidArrayAddrs;
std::vector<int> ValidArrayCounts;

bool CheckClassName(
    const std::string& ClassName,
    const std::vector<char>& requiredOrder,
    size_t maxOffset // 允许字符间隔的阈值（最大相距 maxOffset 个字符）
) {
    // 按给定顺序做模糊子序列匹配，用于兼容 UE 类名中的版本后缀或中间修饰段。
    // 每个字符必须在上一字符之后 maxOffset 范围内出现，避免跨整段类名误匹配。
    size_t start = 0; // 查找起始位置
    for (char target : requiredOrder) {
        size_t end = start + maxOffset + 1; // 允许间隔 maxOffset 字符（最多检查到 start + maxOffset 位置）
        // 找到第一个符合的字符位置
        size_t pos = ClassName.find(target, start);
        if (pos == std::string::npos || pos > end) {
            return false;
        }
        start = pos + 1;
    }
    return true;
}


namespace GData
{
    std::vector<GActor> AActor;
    std::vector<Character> ACharacter;
    std::vector<Character> ADeadCharacter;
    std::vector<Pickup> APickup;
    std::vector<Pickup> ADbug;
    std::vector<Box> ABox;
    std::vector<Box> ADBox;
    std::vector<CodedLock> ACodedLock;
    std::vector<Exit> AExit;
    std::vector<Character> DrawACharacter;
    std::vector<Character> DrawTacticalDead;
    std::vector<Box> DrawABox;
    std::vector<Box> DrawADBox;
    uint64_t PlayerController;
    std::atomic<uint64_t> APawn{ 0 };
    Character LPlayere;
    GameData Game;
    uint64_t LastWeaponGUID;
    uint64_t LastWeaponID;
    float LastBulletSpeed = 80000;
    std::atomic<uint64_t> FCameraCacheEntry{ 0 };
    std::atomic<uint64_t> MatrixPrt{ 0 };
}

GameData::GameData()
{
}

uint64_t GetNewPrt(uint64_t Base , uint64_t Prt) {

    uint64_t AULevel = mem::ReadEx<uintptr_t>(Prt);
    int EncLevel = mem::ReadEx<int>(Prt + 0x8);
    int func_index = mem::ReadEx<int>(Base + (开关.国际服 ? 0x13119D00 : 0x12F4C3C0));
    long open_enc = mem::ReadEx<int>(Base + (开关.国际服 ? 0x13119D04 : 0x12F4C3C4));
    int enc_param = mem::ReadEx<int>(Base + (开关.国际服 ? 0x13119D08 : 0x12F4C3C8));
    if (EncLevel >= 0 && EncLevel < 0x20 && _bittest(&open_enc, EncLevel))
    {
        func_index += EncLevel;
        if (func_index < 0 || func_index > 0xC9) func_index = 200;

        // 计算函数指针地址
        uint64_t func_addr = Base + (开关.国际服 ? 0x12809790 : 0x1264AEB0) + func_index * 8;
        uint64_t func_ptr = mem::ReadEx<uint64_t>(func_addr);
        if (!mem::IsValidPointer(func_ptr)) return AULevel;

        // 申请可写但不可执行内存，写入后再改为只读可执行，避免 RWX。
        PVOID shellcode = VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (!shellcode) return AULevel;

        if (!mem::Read(func_ptr, shellcode, 64)) {
            VirtualFree(shellcode, 0, MEM_RELEASE);
            return AULevel;
        }
        DWORD oldProtect = 0;
        if (!VirtualProtect(shellcode, 64, PAGE_EXECUTE_READ, &oldProtect)) {
            VirtualFree(shellcode, 0, MEM_RELEASE);
            return AULevel;
        }
        FlushInstructionCache(GetCurrentProcess(), shellcode, 64);

        // 定义并调用函数
        using DecryptFunc = uint64_t(__fastcall*)(int);
        DecryptFunc pDecrypt = reinterpret_cast<DecryptFunc>(shellcode);
        uint64_t decryptionKey = pDecrypt(enc_param);

        VirtualFree(shellcode, 0, MEM_RELEASE);

        // 应用解密结果
        AULevel ^= decryptionKey;
    }
    return AULevel;
}

void GameData::UpdateData(uintptr_t Base)
{
    // 先刷新版本相关偏移，再读取 GameInstance/World/关卡与对象数组。
    // 该函数只更新世界级索引；角色属性由 Character 系列方法继续解析。
    UpOff();
    //开关.调试模式 = true;
    const bool current = GamePositions::CurrentBuild();
    uintptr_t _prefetchGameInstance = 0;
    static uint64_t s_cacheWorld = 0;
    if (current) {
        if (!mem::Read(Base + Off.Uworld, &Uworld, sizeof(Uworld))) Uworld = 0;
        GamePositions::SetWorld(Uworld);
        if (!mem::IsValidPointer(Uworld)) {
            Uworld = 0;
            return;
        }
        // [离散读] UWorld 一级字段一次批读：NetDriver / GameState / GameInstance / ULevels
        uint64_t _net = 0, _gs = 0, _gi = 0; uintptr_t _lv = 0; int _lvc = 0;
        mem::ReadSpec _s[5] = {
            {Uworld + Off.NetDriver, &_net, sizeof(_net)},
            {Uworld + Off.GameState, &_gs, sizeof(_gs)},
            {Uworld + Off.GameInstance, &_gi, sizeof(_gi)},
            {Uworld + Off.ULevelArray, &_lv, sizeof(_lv)},
            {Uworld + Off.ULevelArray_Count, &_lvc, sizeof(_lvc)},
        };
        mem::ReadBatch(_s, 5);   // 5 读 -> 1 IOCTL
        NetDriver = _net & 0xFFFFFFFFFFULL;
        {
            const auto resolve_gs = [](std::uint64_t raw) -> std::uint64_t {
                const auto low = raw & 0xFFFFFFFFFFULL;
                const auto valid = [](std::uint64_t c) -> bool {
                    if (!mem::IsValidPointer(c) || (c & 7)) return false;
                    std::uint64_t arr = 0; std::uint32_t cnt = 0;
                    if (!mem::Read(c + 0x388, &arr, sizeof(arr)) ||
                        !mem::Read(c + 0x390, &cnt, sizeof(cnt))) return false;
                    if (cnt > 4096u) return false;
                    if (cnt && (!mem::IsValidPointer(arr) || (arr & 7))) return false;
                    return true;
                };
                if (valid(low)) return low;
                auto key = GamePositions::ProtectedPointerKey();
                auto decoded = (low ^ key) & 0xFFFFFFFFFFULL;
                if (decoded != low && valid(decoded)) return decoded;
                GamePositions::InvalidateProtectedPointerKey();
                const auto key2 = GamePositions::ProtectedPointerKey();
                if (key2 != key) {
                    decoded = (low ^ key2) & 0xFFFFFFFFFFULL;
                    if (decoded != low && valid(decoded)) return decoded;
                }
                return low;
            };
            ADFMGameState = resolve_gs(_gs);
        }
        {
            const auto gi_valid = [](std::uint64_t c) -> bool {
                if (!mem::IsValidPointer(c) || (c & 7)) return false;
                uint64_t lp = 0; uint32_t cnt = 0;
                if (!mem::Read(c + Off.LocalPlayers, &lp, sizeof(lp)) ||
                    !mem::Read(c + Off.LocalPlayers + 8, &cnt, sizeof(cnt))) return false;
                return mem::IsValidPointer(lp) && (lp & 7) == 0 && cnt > 0 && cnt <= 16;
            };
            auto gi = GamePositions::ResolveProtectedPointer(_gi, gi_valid);
            if (!gi) gi = _gi & 0xFFFFFFFFFFULL;
            _prefetchGameInstance = gi;
        }
        ULevels = _lv; ULevelsCount = _lvc;
    } else {
        Uworld = mem::ReadEx<uintptr_t>(Base + Off.Uworld);
    }
    if (Uworld != s_cacheWorld) {
        // Actor addresses are recycled across matches; never reuse last match's
        // health/alive/death values for a new world.
        s_cacheWorld = Uworld;
        ClearCharacterCaches();
    }
    if (!current) NetDriver = mem::ReadEx<uintptr_t>(Uworld + Off.NetDriver) & 0xFFFFFFFFFFULL;

    //检测到进入大厅或靶场逻辑
    if (!current) ADFMGameState = mem::ReadEx<uintptr_t>(Uworld + Off.GameState) & 0xFFFFFFFFFFULL;
    if (mem::ReadEx<int>(ADFMGameState + Off.FName) == 0 && !开关.台服 && !current)
    {
        ADFMGameState = GetNewPrt(Base, Uworld + Off.GameState);
    }

    if (GetFname(mem::ReadEx<int>(ADFMGameState + Off.FName)) == "BP_GameState_IrisSafeHouse_C")
    {
        开关.靶场 = true;
        Map::MapObj = 0;
        Map::MiniMapObj = 0;
        PackBoxlevel.clear();
        AFPrt.clear();
        //mem::ClearAddressCache();
    }
    else
    {
        开关.靶场 = false;
    }

    // [地图修复] DFMGameState 并没有 0x660 的 MapConfig 字段（SDK 已确认，旧实现恒读 0 -> 永远"大厅"）。
    // 实测当前构建(国服/加密)地图 ID 在 GameState+0x5E0（+0x720 为其副本）：2201 = 零号大坝。
    auto _mapIdValid = [](uint32_t v) {
        return v == 0 || (v >= 1900 && v <= 2000) || (v >= 2200 && v <= 2300) ||
               (v >= 3900 && v <= 4000) || (v >= 8100 && v <= 8200) || (v >= 8800 && v <= 8900);
    };
    uint32_t _mc = 0;
    if (mem::IsValidPointer(ADFMGameState)) {
        if (current) {
            _mc = mem::ReadEx<uint32_t>(ADFMGameState + 0x5E0);
            if (!_mapIdValid(_mc)) _mc = mem::ReadEx<uint32_t>(ADFMGameState + 0x720);
            if (!_mapIdValid(_mc)) _mc = 0;
        } else {
            _mc = mem::ReadEx<uint32_t>(ADFMGameState + Off.MapConfig + 0x10);
        }
    }
    MapConfig = _mc;
//printf("%d\n", MapConfig);

    if (MapConfig == 0)
    {
        开关.当前地图 = u8"大厅";
        开关.大战场 = false;
    }
    else if (MapConfig >= 2200 && MapConfig <= 2300)
    {
        开关.当前地图 = u8"零号大坝";
        开关.大战场 = false;
    }
    else if (MapConfig >= 1900 && MapConfig <= 2000)
    {
        开关.当前地图 = u8"长弓溪谷";
        开关.大战场 = false;
    }
    else if (MapConfig >= 8100 && MapConfig <= 8200)
    {
        开关.当前地图 = u8"巴克什";
        开关.大战场 = false;
    }
    else if (MapConfig >= 3900 && MapConfig <= 4000)
    {
        开关.当前地图 = u8"航天基地";
        开关.大战场 = false;
    }
    else if (MapConfig >= 8800 && MapConfig <= 8900)
    {
        开关.当前地图 = u8"潮汐监狱";
        开关.大战场 = false;
    }
    else {

        开关.当前地图 = u8"未知";
        开关.大战场 = true;
    }

    // 靶场(训练场)单独标注，避免被 MapConfig==0 误显示为"大厅"
    if (开关.靶场) 开关.当前地图 = u8"靶场";


    // No matrix RVA is supplied for this version; use the existing camera
    // projection path rather than dereferencing the previous build's RVA.
    uintptr_t MatrixTemp = current ? 0 : mem::ReadEx<uintptr_t>(Base + Off.Matrix);
    // Whether projection uses camera information (component decoding is separate).
    开关.已加密 = current || !mem::IsValidPointer(MatrixTemp);
    //开关.已加密 = true;

    /*if (开关.已加密 && MatrixTemp == 0)
    {
        printf("检测到游戏进程已结束 正在准备重置\n");
        VMMDLL_ConfigSet(DmaData::vHandle, VMMDLL_OPT_REFRESH_ALL, 1);
        DmaData::PID = mem::Get_Process_Id("DeltaForceClient-Win64-Shipping.exe");
        mem::Baseaddr = mem::Get_Moduleaddr(DmaData::vHandle, DmaData::PID, "DeltaForceClient-Win64-Shipping.exe");
        g_FnameCache.clear();
    }*/

    GData::MatrixPrt = current ? 0 : mem::ReadEx<uintptr_t>(MatrixTemp + 0x20) + 0x280;

    uintptr_t GameInstance = current ? _prefetchGameInstance : (mem::ReadEx<uintptr_t>(Uworld + Off.GameInstance) & 0xFFFFFFFFFFULL);
    uintptr_t LocalPlayers = 0;
    uintptr_t UPlayer = 0;
    uintptr_t resolvedPC = 0, resolvedPawn = 0;
    if (current && mem::IsValidPointer(GameInstance)) {
        LocalPlayers = mem::ReadEx<uintptr_t>(GameInstance + Off.LocalPlayers) & 0xFFFFFFFFFFULL;
        if (!mem::IsValidPointer(LocalPlayers)) {
            LocalPlayers = GamePositions::ResolveProtectedPointer(
                mem::ReadEx<uintptr_t>(GameInstance + Off.LocalPlayers),
                [](std::uint64_t c) { return mem::IsValidPointer(c) && (c & 7) == 0; });
        }
        uint64_t ps_array = 0; uint32_t ps_count = 0;
        if (mem::IsValidPointer(ADFMGameState)) {
            mem::Read(ADFMGameState + 0x388, &ps_array, sizeof(ps_array));
            mem::Read(ADFMGameState + 0x390, &ps_count, sizeof(ps_count));
        }
        auto in_player_array = [&](uint64_t ps) -> bool {
            if (!mem::IsValidPointer(ps) || (ps & 7)) return false;
            if (mem::IsValidPointer(ps_array) && ps_count > 0 && ps_count <= 4096) {
                const uint32_t scan = ps_count < 64 ? ps_count : 64;
                for (uint32_t i = 0; i < scan; ++i) {
                    uint64_t e = 0;
                    if (!mem::Read(ps_array + static_cast<uint64_t>(i) * 8ULL, &e, sizeof(e))) break;
                    if ((e & 0xFFFFFFFFFFULL) == ps) return true;
                }
                return false;
            }
            uint32_t name_id = 0;
            return mem::Read(ps + 0x1C, &name_id, sizeof(name_id));
        };
        if (mem::IsValidPointer(LocalPlayers)) {
            const auto key = GamePositions::ProtectedPointerKey();
            const uint64_t up_raw = mem::ReadEx<uintptr_t>(LocalPlayers + Off.UPlayer);
            const uint64_t up_cands[2] = {up_raw & 0xFFFFFFFFFFULL,
                ((up_raw & 0xFFFFFFFFFFULL) ^ key) & 0xFFFFFFFFFFULL};
            for (uint64_t up : up_cands) {
                if (!mem::IsValidPointer(up) || (up & 7)) continue;
                const uint64_t pc_raw = mem::ReadEx<uintptr_t>(up + Off.PlayerController);
                const uint64_t pc_cands[2] = {pc_raw & 0xFFFFFFFFFFULL,
                    ((pc_raw & 0xFFFFFFFFFFULL) ^ key) & 0xFFFFFFFFFFULL};
                for (uint64_t pc : pc_cands) {
                    if (!mem::IsValidPointer(pc) || (pc & 7)) continue;
                    const uint64_t pawn_raw = mem::ReadEx<uintptr_t>(pc + Off.APawn);
                    const uint64_t pawn_cands[2] = {pawn_raw & 0xFFFFFFFFFFULL,
                        ((pawn_raw & 0xFFFFFFFFFFULL) ^ key) & 0xFFFFFFFFFFULL};
                    for (uint64_t pawn : pawn_cands) {
                        if (!mem::IsValidPointer(pawn) || (pawn & 7)) continue;
                        uint64_t back = 0;
                        if (!mem::Read(pawn + 0x390, &back, sizeof(back))) continue;
                        if (!in_player_array(back & 0xFFFFFFFFFFULL)) continue;
                        resolvedPC = pc; resolvedPawn = pawn;
                        break;
                    }
                    if (resolvedPawn) break;
                }
                if (resolvedPawn) break;
            }
        }
        if (resolvedPC) {
            GData::PlayerController = resolvedPC;
            GData::APawn = resolvedPawn;
        } else {
            UPlayer = mem::ReadEx<uintptr_t>(LocalPlayers + Off.UPlayer) & 0xFFFFFFFFFFULL;
            GData::PlayerController = mem::ReadEx<uintptr_t>(UPlayer + Off.PlayerController) & 0xFFFFFFFFFFULL;
            GData::APawn = mem::ReadEx<uintptr_t>(GData::PlayerController + Off.APawn) & 0xFFFFFFFFFFULL;
        }
        if (!mem::IsValidPointer(GData::PlayerController)) {
            auto ServerConnection = mem::ReadEx<uintptr_t>(NetDriver + Off.ServerConnection) & 0xFFFFFFFFFFULL;
            GData::PlayerController = mem::ReadEx<uintptr_t>(ServerConnection + Off.PlayerController) & 0xFFFFFFFFFFULL;
        }
    } else {
        LocalPlayers = mem::ReadEx<uintptr_t>(GameInstance + Off.LocalPlayers) & 0xFFFFFFFFFFULL;
        UPlayer = mem::ReadEx<uintptr_t>(LocalPlayers + Off.UPlayer) & 0xFFFFFFFFFFULL;
        GData::PlayerController = mem::ReadEx<uintptr_t>(UPlayer + Off.PlayerController) & 0xFFFFFFFFFFULL;
        if (!mem::IsValidPointer(GData::PlayerController) || 开关.已加密)
        {
            auto ServerConnection = mem::ReadEx<uintptr_t>(NetDriver + Off.ServerConnection) & 0xFFFFFFFFFFULL;
            GData::PlayerController = mem::ReadEx<uintptr_t>(ServerConnection + Off.PlayerController) & 0xFFFFFFFFFFULL;
        }
        GData::APawn = mem::ReadEx<uintptr_t>(GData::PlayerController + Off.APawn) & 0xFFFFFFFFFFULL;
    }
    if (mem::ReadEx<int>(GData::APawn + Off.FName) == 0 && !开关.台服 && !current)
    {
        GData::APawn = GetNewPrt(Base, GData::PlayerController + Off.APawn);
    }

    // [SCENE] 场景识别：依本地被 Possess 的 Pawn 类名区分 大厅 / 靶场 / 对局。
    // 大厅与靶场同属 IrisSafeHouse 图、GameState 一致，仅凭 GameState 无法区分；
    // 本地 Pawn 类名才是可靠判据：
    //   BP_DFMCharacter_Range_C     -> 靶场(2)
    //   BP_DFMCharacter_SafeHouse_C -> 大厅(1)
    //   BP_DFMCharacter_C / AI_DT   -> 对局(3)
    {
        std::string pawnCls;
        if (mem::IsValidPointer(GData::APawn)) {
            int fnIdx = mem::ReadEx<int>(GData::APawn + Off.FName);
            pawnCls = GetFname(fnIdx);
        }
        int scene = 0;
        if (pawnCls.find("Range") != std::string::npos)              scene = 2;
        else if (pawnCls.find("SafeHouse") != std::string::npos)     scene = 1;
        else if (pawnCls.find("DFMCharacter") != std::string::npos
              || pawnCls.find("AI_DT") != std::string::npos)         scene = 3;
        开关.场景 = scene;
        开关.是否对局 = (scene == 3);
        // SafeHouse GameState is shared by the lobby and training range, so
        // use the possessed Pawn to publish the correct OSD map label.
        if (scene == 1) {
            开关.靶场 = false;
            开关.大战场 = false;
            开关.当前地图 = u8"大厅";
        } else if (scene == 2) {
            开关.靶场 = true;
            开关.大战场 = false;
            开关.当前地图 = u8"靶场";
        } else if (scene == 3) {
            开关.靶场 = false;
        }
        static int lastScene = -1;
        static std::string lastMap;
        const auto mapName = 开关.当前地图.get();
        if (scene != lastScene || mapName != lastMap) {
            LOG_INFO("Scene", "场景=%d 靶场=%d 地图=%s", scene, (int)开关.靶场, mapName.c_str());
            lastScene = scene;
            lastMap = mapName;
        }
        static auto lastDbg = std::chrono::steady_clock::now();
        auto nowDbg = std::chrono::steady_clock::now();
        if (nowDbg - lastDbg >= std::chrono::seconds(3)) {
            LOG_DEBUG("Scene", "场景=%d pawn=%s PC=0x%llX APawn=0x%llX 靶场=%d 地图=%s",
                scene, pawnCls.c_str(),
                (unsigned long long)GData::PlayerController, (unsigned long long)GData::APawn,
                (int)开关.靶场, mapName.c_str());
            lastDbg = nowDbg;
        }
    }

    if (开关.当前地图 != u8"大厅" && !开关.靶场)
    {
        NetDriver = mem::ReadEx<uintptr_t>(Uworld + Off.NetDriver) & 0xFFFFFFFFFFULL;

        if (开关.已加密)
        {
            NetDriverArray = mem::ReadEx<uintptr_t>(NetDriver + Off.NetDriverArray);
            NetDriverArray_Count = mem::ReadEx<int>(NetDriver + Off.NetDriverArray_Count);

        }
        else
        {
            NetDriverArray = mem::ReadEx<uintptr_t>(NetDriver + Off.NetDriverArray2);
            NetDriverArray_Count = mem::ReadEx<int>(NetDriver + Off.NetDriverArray2_Count);
        }

        if (NetDriverArray_Count < 0 || NetDriverArray_Count > 8000) NetDriverArray_Count = 8000;
    }
    else {
        NetDriverArray_Count = 0;
    }




    if (current) {
        // [离散读] ULevels / ULevelsCount 已在 UWorld 一级字段批读中完成
    } else {
        ULevels = mem::ReadEx<uintptr_t>(Uworld + Off.ULevelArray);
        ULevelsCount = mem::ReadEx<int>(Uworld + Off.ULevelArray_Count);
    }

    if (ULevelsCount < 0 || ULevelsCount > 4096 || !mem::IsValidPointer(ULevels)) ULevelsCount = 0;

    // The current reference traverses Levels[0]->Actors in every scene.
    // Actor arrays are ULevel fields, not UWorld::StreamingLevels.
    if (current) {
        if (ULevelsCount > 0 && mem::Read(ULevels, &ULevel, sizeof(ULevel)) && mem::IsValidPointer(ULevel)) {
            // [离散读] 关卡 Actor 数组 + 数量一次批读
            uintptr_t _wa = 0; int _wac = 0;
            mem::ReadSpec _s[2] = {
                {ULevel + Off.WorldArray, &_wa, sizeof(_wa)},
                {ULevel + Off.WorldArray_Count, &_wac, sizeof(_wac)},
            };
            mem::ReadBatch(_s, 2);   // 2 读 -> 1 IOCTL
            WorldArray = _wa; WorldArray_Count = _wac;
            if (!mem::IsValidPointer(WorldArray) || WorldArray_Count > 200000) WorldArray_Count = 0;
        }
    }
    else if (开关.当前地图 == u8"大厅" && !开关.大战场 && 开关.靶场)
    {
        ULevel = mem::ReadEx<uintptr_t>(ULevels);
        WorldArray = mem::ReadEx<uintptr_t>(ULevel + Off.WorldArray);
        WorldArray_Count = mem::ReadEx<int>(ULevel + Off.WorldArray_Count);
        if (WorldArray_Count < 0 || WorldArray_Count > 3000) WorldArray_Count = 3000;
    }
    else {
        WorldArray_Count = 0;
    }

    static bool 上次需要融合 = false;
    static std::chrono::steady_clock::time_point 上次更新时间 = std::chrono::steady_clock::now();
    bool 当前需要融合 = (!开关.靶场);

    if (!current && 开关.已加密)
    {
        auto 当前时间 = std::chrono::steady_clock::now();
        auto 时间间隔 = std::chrono::duration_cast<std::chrono::seconds>(当前时间 - 上次更新时间).count();

        if (当前需要融合)
        {
            if (!上次需要融合 || 时间间隔 >= 30)
            {
                if (!上次需要融合)
                {
                    ValidArrayAddrs.clear();
                    ValidArrayCounts.clear();
                }

                //printf("[ULevel Update] 开始更新有效数组...\n");
                for (int i = 0; i < ULevelsCount; i++)
                {
                    uintptr_t levelAddr = mem::ReadEx<uintptr_t>(ULevels + i * 0x8);
                    if (!mem::IsValidPointer(levelAddr)) continue;
                    uintptr_t actorArray = mem::ReadEx<uintptr_t>(levelAddr + Off.WorldArray);
                    int actorCount = mem::ReadEx<int>(levelAddr + Off.WorldArray + 8);
                    if (!mem::IsValidPointer(actorArray) || actorCount <= 0) continue;

                    std::vector<uint64_t> levelActors(actorCount);
                    mem::ReadTArry(actorArray, actorCount, levelActors.data());

                    int validCount = 0;
                    for (int j = 0; j < actorCount; j++)
                    {
                        uint64_t objaddr = levelActors[j];
                        if (!mem::IsValidPointer(objaddr)) continue;

                        // 检查是否已存在（不仅在AFPrt中，也在现有的ValidArrayAddrs中）
                        bool isDuplicate = false;
                        for (const auto& a : AFPrt)
                        {
                            if (objaddr == a.Objaddr)
                            {
                                isDuplicate = true;
                                break;
                            }
                        }
                        if (isDuplicate) continue;

                        // 检查是否已在现有数组中存在
                        bool alreadyInArray = false;
                        for (const auto& addr : ValidArrayAddrs)
                        {
                            if (actorArray == addr)
                            {
                                alreadyInArray = true;
                                break;
                            }
                        }

                        if (!alreadyInArray)
                        {
                            int id = mem::ReadEx<int>(objaddr + Off.FName);
                            std::string name = GetFname(id);
                            GActor actor(objaddr, id);
                            actor.ClassName = name;

                            if (actor.IsAActor())
                            {
                                validCount++;
                            }
                        }
                    }

                    if (validCount > 0)
                    {
                        bool exists = false;
                        for (const auto& addr : ValidArrayAddrs)
                        {
                            if (actorArray == addr)
                            {
                                exists = true;
                                break;
                            }
                        }

                        if (!exists)
                        {
                            ValidArrayAddrs.push_back(actorArray);
                            ValidArrayCounts.push_back(actorCount);
                            //printf("   [ULevel %d] 新增有效对象: %d | Addr: %p\n", i, validCount, actorArray);
                        }
                    }
                }
                //printf("[ULevel Update] 更新完成，当前缓存数组数量: %zu\n", ValidArrayAddrs.size());
                上次更新时间 = 当前时间;
            }
        }
        else if (上次需要融合)
        {
            ValidArrayAddrs.clear();
            ValidArrayCounts.clear();
            //printf("[ULevel] 停止融合，清空缓存数组\n");
        }

        上次需要融合 = 当前需要融合;
    }

}


void Character::Update()
{
    // 单角色同步更新入口：按依赖层级批量读取，先解析指针链，再读取数值字段。
    // ScatterData 的常规路径使用 UpdateBatch，以进一步合并多个角色的请求。
    if (this->Objaddr == GData::APawn) {
        bisMy = true;
    }

    // [离散读] 原实现逐字段 ReadEx（约 25 次/角色/帧；GetData 里 16 个角色 = 400 次单发 IOCTL/轮）。
    // 改按依赖层级分 3 个批次：L0 一级指针 -> L1 二级指针/原子字段 -> L2 数值字段，每批一条 READ_BATCH。
    struct L0Fields {
        uintptr_t HealthComp, APlayerState, BlackBoard, USkeletalMeshComponent,
                  CharacterEquip, CharacterMovement, Root;
        uint64_t AICharacterTags;
    } l0{};
    const uint64_t obj = this->Objaddr;
    mem::ReadSpec r0[] = {
        { obj + Off.HealthComp,             &l0.HealthComp,             sizeof(uintptr_t) },
        { obj + Off.APlayerState,           &l0.APlayerState,           sizeof(uintptr_t) },
        { obj + Off.BlackBoard,             &l0.BlackBoard,             sizeof(uintptr_t) },
        { obj + Off.USkeletalMeshComponent, &l0.USkeletalMeshComponent, sizeof(uintptr_t) },
        { obj + Off.CharacterEquip,         &l0.CharacterEquip,         sizeof(uintptr_t) },
        { obj + Off.CharacterMovement,      &l0.CharacterMovement,      sizeof(uintptr_t) },
        { obj + Off.RootComponent,          &l0.Root,                   sizeof(uintptr_t) },
        { obj + Off.AICharacterTags,        &l0.AICharacterTags,        sizeof(uint64_t) },
    };
    mem::ReadBatch(r0, sizeof(r0) / sizeof(r0[0]));

    const bool objValid = mem::IsValidPointer(obj);
    HealthComp = objValid ? ResolveOwnedComponent(obj, l0.HealthComp) : 0;
    APlayerState = l0.APlayerState & 0xFFFFFFFFFFULL;
    BlackBoard = objValid ? ResolveOwnedComponent(obj, l0.BlackBoard) : 0;
    USkeletalMeshComponent = objValid ? ResolveOwnedComponent(obj, l0.USkeletalMeshComponent) : 0;
    CharacterEquip = objValid ? ResolveOwnedComponent(obj, l0.CharacterEquip) : 0;
    CharacterMovement = objValid ? ResolveOwnedComponent(obj, l0.CharacterMovement) : 0;
    RootComponent = GamePositions::ResolveRootComponent(obj, l0.Root);
    AICharacterTags = l0.AICharacterTags & 0xFFFFFFFFFFULL;
    bIsAI = !mem::IsValidPointer(APlayerState);

    struct L1Fields {
        uintptr_t GPAttributeSetHealth, EquipedArmorInfoArray, EquipmentInfoArray, PlayerNamePtr;
        int cotne;
        int EquipedArmorInfoArrayCount, EquipmentInfoArrayCount;
        bool bIsPlayerAI;
        DWORD32 TeamId, camp;
        uint64_t HeroID;
        uint8_t AITags;
    } l1{};
    std::vector<mem::ReadSpec> r1;
    r1.reserve(8);
    r1.push_back({ HealthComp + Off.GPAttributeSetHealth, &l1.GPAttributeSetHealth, sizeof(uintptr_t) });
    if (mem::IsValidPointer(CharacterEquip)) {
        r1.push_back({ CharacterEquip + Off.EquipedArmorInfoArray, &l1.EquipedArmorInfoArray, sizeof(uintptr_t) });
        r1.push_back({ CharacterEquip + Off.EquipedArmorInfoArray + 0x8, &l1.EquipedArmorInfoArrayCount, sizeof(int) });
        if (GamePositions::CurrentBuild()) {
            r1.push_back({ CharacterEquip + position_current::CharacterEquipEquipmentArrayOffset,
                           &l1.EquipmentInfoArray, sizeof(uintptr_t) });
            r1.push_back({ CharacterEquip + position_current::CharacterEquipEquipmentArrayOffset + 0x8,
                           &l1.EquipmentInfoArrayCount, sizeof(int) });
        }
    }
    r1.push_back({ USkeletalMeshComponent + Off.BoneArray + 0x8, &l1.cotne, sizeof(int) });
    if (!bIsAI) {
        if (Off.bIsPlayerAI) r1.push_back({ APlayerState + Off.bIsPlayerAI, &l1.bIsPlayerAI, sizeof(bool) });
        r1.push_back({ APlayerState + Off.TeamId, &l1.TeamId, sizeof(DWORD32) });
        r1.push_back({ APlayerState + Off.camp, &l1.camp, sizeof(DWORD32) });
        r1.push_back({ APlayerState + Off.HeroID, &l1.HeroID, sizeof(uint64_t) });
        if (APlayerState) r1.push_back({ APlayerState + Off.PlayerNamePrivate, &l1.PlayerNamePtr, sizeof(uintptr_t) });
    } else {
        r1.push_back({ AICharacterTags, &l1.AITags, sizeof(uint8_t) });
    }
    mem::ReadBatch(r1.data(), r1.size());

    GPAttributeSetHealth = ResolveHealthSetPointer(l1.GPAttributeSetHealth);
    EquipedArmorInfoArray = l1.EquipedArmorInfoArray & 0xFFFFFFFFFFULL;
    EquipedArmorInfoArray_Count = static_cast<DWORD32>(armor_data::ValidInfoCount(l1.EquipedArmorInfoArrayCount));
    const uintptr_t equipmentInfoArray = l1.EquipmentInfoArray & 0xFFFFFFFFFFULL;
    const int equipmentInfoCount = armor_data::ValidInfoCount(l1.EquipmentInfoArrayCount);
    cotne = l1.cotne;

    if (!bIsAI) {
        bIsPlayerAI = l1.bIsPlayerAI;
        // 0x4C8 is not GPPlayerState::bFinishGame (it is 1 for every remote
        // human player in live matches); only drop real bot PlayerStates.
        if (bIsPlayerAI) this->Objaddr = 0;
        TeamId = l1.TeamId;
        camp = l1.camp;
        if (开关.大战场) {
            TeamId = camp;
            if (TeamId == GData::LPlayere.TeamId) this->Objaddr = 0;
        } else {
            if (TeamId == GData::LPlayere.TeamId) BisMyTeam = true;
        }
        HeroID = l1.HeroID;
    } else {
        AITags = l1.AITags;
        PlayerNamePrivate = GetAIName(AITags);
    }

    struct L2Fields {
        float IsAlive = 0.0f, MaxHealth = 0.0f, BodyArmorAttr = 0.0f, HelmetArmorAttr = 0.0f;
        ArmorSlotFields armor[armor_data::kMaxInfoCount]{};
        EquipmentDurabilityFields equipmentHelmet{}, equipmentArmor{};
        wchar_t name[18];
    } l2{};
    std::vector<mem::ReadSpec> r2;
    r2.reserve(7);
    r2.push_back({ GPAttributeSetHealth + Off.IsAlive, &l2.IsAlive, sizeof(float) });
    if (!bIsAI && l1.PlayerNamePtr) r2.push_back({ l1.PlayerNamePtr, l2.name, sizeof(l2.name) });
    if (this->Objaddr) {
        r2.push_back({ GPAttributeSetHealth + Off.MaxHealth, &l2.MaxHealth, sizeof(float) });
        r2.push_back({ GPAttributeSetHealth + 0x68 + 0x08, &l2.BodyArmorAttr, sizeof(float) });
        r2.push_back({ GPAttributeSetHealth + 0x90 + 0x08, &l2.HelmetArmorAttr, sizeof(float) });
        if (mem::IsValidPointer(EquipedArmorInfoArray)) {
            const int armorCount = armor_data::ValidInfoCount(static_cast<int>(EquipedArmorInfoArray_Count));
            for (int index = 0; index < armorCount; ++index) {
                const uintptr_t item = EquipedArmorInfoArray + static_cast<uintptr_t>(index) * kArmorInfoSize;
                auto& slot = l2.armor[index];
                r2.push_back({ item + kArmorInfoType, &slot.type, sizeof(slot.type) });
                r2.push_back({ item + kArmorInfoItemID, &slot.id, sizeof(slot.id) });
                r2.push_back({ item + kArmorInfoArmorHP, &slot.hp, sizeof(slot.hp) });
                r2.push_back({ item + kArmorInfoLevel, &slot.level, sizeof(slot.level) });
            }
        }
        if (mem::IsValidPointer(equipmentInfoArray)) {
            const int helmetIndex = position_current::EquipmentSlotHelmet;
            const int armorIndex = position_current::EquipmentSlotBodyArmor;
            if (armor_data::HasInfoSlot(equipmentInfoCount, static_cast<size_t>(helmetIndex))) {
                const uintptr_t item = equipmentInfoArray + static_cast<uintptr_t>(helmetIndex) *
                    position_current::EquipmentInfoStride;
                r2.push_back({ item + position_current::EquipmentInfoItemIdOffset,
                               &l2.equipmentHelmet.itemId, sizeof(l2.equipmentHelmet.itemId) });
                r2.push_back({ item + position_current::EquipmentInfoDurabilityOffset,
                               &l2.equipmentHelmet.durability, sizeof(l2.equipmentHelmet.durability) });
            }
            if (armor_data::HasInfoSlot(equipmentInfoCount, static_cast<size_t>(armorIndex))) {
                const uintptr_t item = equipmentInfoArray + static_cast<uintptr_t>(armorIndex) *
                    position_current::EquipmentInfoStride;
                r2.push_back({ item + position_current::EquipmentInfoItemIdOffset,
                               &l2.equipmentArmor.itemId, sizeof(l2.equipmentArmor.itemId) });
                r2.push_back({ item + position_current::EquipmentInfoDurabilityOffset,
                               &l2.equipmentArmor.durability, sizeof(l2.equipmentArmor.durability) });
            }
        }
    }
    mem::ReadBatch(r2.data(), r2.size());

    IsAlive = l2.IsAlive;
    if (IsAlive == 2)
        this->Objaddr = 0;
    if (!bIsAI) {
        if (l2.name[0]) PlayerNamePrivate = WstringToUTF8(l2.name);
        else PlayerNamePrivate.clear();
    }
    if (this->Objaddr) {
        MaxHealth = l2.MaxHealth;
        const ArmorStats armor = ResolveArmorStats(static_cast<int>(EquipedArmorInfoArray_Count), l2.armor,
            l2.BodyArmorAttr, l2.HelmetArmorAttr);
        ArmorStats resolvedArmor = armor;
        if (GamePositions::CurrentBuild()) {
            PreferEquipmentSlot(resolvedArmor, l2.equipmentHelmet, true);
            PreferEquipmentSlot(resolvedArmor, l2.equipmentArmor, false);
        }
        EquipTarryType[0] = resolvedArmor.helmetType;
        EquipTarryType[1] = resolvedArmor.bodyType;
        EquipTarryLevel[0] = resolvedArmor.helmetLevel;
        EquipTarryLevel[1] = resolvedArmor.bodyLevel;
        ArmorHP[0] = resolvedArmor.helmetHp;
        ArmorHP[1] = resolvedArmor.bodyHp;
    }
}

// [离散读] 跨角色分批更新：所有角色 L0 一次批读、L1 一次、L2 一次。
// 16 个角色时 IOCTL 从 16*3=48 降到 3（超过 256 条/4KB 时客户端自动再拆）。
void Character::UpdateBatch(std::vector<Character>& list,
                            std::vector<Character>* deadOut)
{
    if (list.empty()) return;
    const size_t n = list.size();

    struct L0Fields {
        uintptr_t HealthComp, APlayerState, BlackBoard, USkeletalMeshComponent,
                  CharacterEquip, CharacterMovement, Root;
        uint64_t AICharacterTags;
    };
    std::vector<L0Fields> l0(n);
    std::vector<mem::ReadSpec> specs;
    specs.reserve(n * 8);
    for (size_t i = 0; i < n; ++i) {
        auto& c = list[i];
        if (c.Objaddr == GData::APawn) c.bisMy = true;
        if (!c.Objaddr) continue;
        const uint64_t obj = c.Objaddr;
        specs.push_back({ obj + Off.HealthComp,             &l0[i].HealthComp,             sizeof(uintptr_t) });
        specs.push_back({ obj + Off.APlayerState,           &l0[i].APlayerState,           sizeof(uintptr_t) });
        specs.push_back({ obj + Off.BlackBoard,             &l0[i].BlackBoard,             sizeof(uintptr_t) });
        specs.push_back({ obj + Off.USkeletalMeshComponent, &l0[i].USkeletalMeshComponent, sizeof(uintptr_t) });
        specs.push_back({ obj + Off.CharacterEquip,         &l0[i].CharacterEquip,         sizeof(uintptr_t) });
        specs.push_back({ obj + Off.CharacterMovement,      &l0[i].CharacterMovement,      sizeof(uintptr_t) });
        specs.push_back({ obj + Off.RootComponent,          &l0[i].Root,                   sizeof(uintptr_t) });
        specs.push_back({ obj + Off.AICharacterTags,        &l0[i].AICharacterTags,        sizeof(uint64_t) });
    }
    mem::ReadBatch(specs.data(), specs.size());   // L0: 全部角色 1 批

    for (size_t i = 0; i < n; ++i) {
        auto& c = list[i];
        const bool objValid = mem::IsValidPointer(c.Objaddr);
        c.HealthComp = objValid ? ResolveOwnedComponent(c.Objaddr, l0[i].HealthComp) : 0;
        c.APlayerState = l0[i].APlayerState & 0xFFFFFFFFFFULL;
        c.BlackBoard = objValid ? ResolveOwnedComponent(c.Objaddr, l0[i].BlackBoard) : 0;
        c.USkeletalMeshComponent = objValid ? ResolveOwnedComponent(c.Objaddr, l0[i].USkeletalMeshComponent) : 0;
        c.CharacterEquip = objValid ? ResolveOwnedComponent(c.Objaddr, l0[i].CharacterEquip) : 0;
        c.CharacterMovement = objValid ? ResolveOwnedComponent(c.Objaddr, l0[i].CharacterMovement) : 0;
        c.RootComponent = GamePositions::ResolveRootComponent(c.Objaddr, l0[i].Root);
        c.AICharacterTags = l0[i].AICharacterTags & 0xFFFFFFFFFFULL;
        c.bIsAI = !mem::IsValidPointer(c.APlayerState);
    }

    struct L1Fields {
        uintptr_t GPAttributeSetHealth, EquipedArmorInfoArray, EquipmentInfoArray, PlayerNamePtr;
        int cotne;
        int EquipedArmorInfoArrayCount, EquipmentInfoArrayCount;
        bool bIsPlayerAI;
        DWORD32 TeamId, camp;
        uint64_t HeroID;
        uint8_t AITags;
    };
    std::vector<L1Fields> l1(n);
    specs.clear();
    for (size_t i = 0; i < n; ++i) {
        auto& c = list[i];
        if (!c.Objaddr) continue;
        specs.push_back({ c.HealthComp + Off.GPAttributeSetHealth, &l1[i].GPAttributeSetHealth, sizeof(uintptr_t) });
        if (mem::IsValidPointer(c.CharacterEquip)) {
            specs.push_back({ c.CharacterEquip + Off.EquipedArmorInfoArray, &l1[i].EquipedArmorInfoArray, sizeof(uintptr_t) });
            specs.push_back({ c.CharacterEquip + Off.EquipedArmorInfoArray + 0x8, &l1[i].EquipedArmorInfoArrayCount, sizeof(int) });
            if (GamePositions::CurrentBuild()) {
                specs.push_back({ c.CharacterEquip + position_current::CharacterEquipEquipmentArrayOffset,
                                  &l1[i].EquipmentInfoArray, sizeof(uintptr_t) });
                specs.push_back({ c.CharacterEquip + position_current::CharacterEquipEquipmentArrayOffset + 0x8,
                                  &l1[i].EquipmentInfoArrayCount, sizeof(int) });
            }
        }
        specs.push_back({ c.USkeletalMeshComponent + Off.BoneArray + 0x8, &l1[i].cotne, sizeof(int) });
        if (!c.bIsAI) {
            if (Off.bIsPlayerAI) specs.push_back({ c.APlayerState + Off.bIsPlayerAI, &l1[i].bIsPlayerAI, sizeof(bool) });
            specs.push_back({ c.APlayerState + Off.TeamId, &l1[i].TeamId, sizeof(DWORD32) });
            specs.push_back({ c.APlayerState + Off.camp, &l1[i].camp, sizeof(DWORD32) });
            specs.push_back({ c.APlayerState + Off.HeroID, &l1[i].HeroID, sizeof(uint64_t) });
            specs.push_back({ c.APlayerState + Off.PlayerNamePrivate, &l1[i].PlayerNamePtr, sizeof(uintptr_t) });
        } else {
            specs.push_back({ c.AICharacterTags, &l1[i].AITags, sizeof(uint8_t) });
        }
    }
    mem::ReadBatch(specs.data(), specs.size());   // L1: 全部角色 1 批

    for (size_t i = 0; i < n; ++i) {
        auto& c = list[i];
        c.GPAttributeSetHealth = ResolveHealthSetPointer(l1[i].GPAttributeSetHealth);
        c.EquipedArmorInfoArray = l1[i].EquipedArmorInfoArray & 0xFFFFFFFFFFULL;
        c.EquipedArmorInfoArray_Count = static_cast<DWORD32>(armor_data::ValidInfoCount(l1[i].EquipedArmorInfoArrayCount));
        c.cotne = l1[i].cotne;
        if (!c.bIsAI) {
            c.bIsPlayerAI = l1[i].bIsPlayerAI;
            // 0x4C8 is not bFinishGame; it filters every remote human player.
            if (c.bIsPlayerAI) c.Objaddr = 0;
            c.TeamId = l1[i].TeamId;
            c.camp = l1[i].camp;
            if (开关.大战场) {
                c.TeamId = c.camp;
                if (c.TeamId == GData::LPlayere.TeamId) c.Objaddr = 0;
            } else {
                if (c.TeamId == GData::LPlayere.TeamId) c.BisMyTeam = true;
            }
            c.HeroID = l1[i].HeroID;
        } else {
            c.AITags = l1[i].AITags;
            c.PlayerNamePrivate = c.GetAIName(c.AITags);
        }
    }

    struct L2Fields {
        float IsAlive = 0.0f, MaxHealth = 0.0f, BodyArmorAttr = 0.0f, HelmetArmorAttr = 0.0f;
        ArmorSlotFields armor[armor_data::kMaxInfoCount]{};
        EquipmentDurabilityFields equipmentHelmet{}, equipmentArmor{};
        wchar_t name[18];
    };
    std::vector<L2Fields> l2(n);
    std::vector<char> slowDue(n, 0);
    const ULONGLONG nowTick = GetTickCount64();
    specs.clear();
    specs.reserve(n * 72);
    for (size_t i = 0; i < n; ++i) {
        auto& c = list[i];
        specs.push_back({ c.GPAttributeSetHealth + Off.IsAlive, &l2[i].IsAlive, sizeof(float) });
        bool due = true;
        if (c.Objaddr) {
            auto it = g_slowCharCache.find(c.Objaddr);
            if (it != g_slowCharCache.end() &&
                nowTick - it->second.last < kSlowCharacterRefreshMs) {
                due = false;
            }
        }
        slowDue[i] = due ? 1 : 0;
        if (!due || !c.Objaddr) continue;
        if (!c.bIsAI && l1[i].PlayerNamePtr) specs.push_back({ l1[i].PlayerNamePtr, l2[i].name, sizeof(l2[i].name) });
        specs.push_back({ c.GPAttributeSetHealth + Off.MaxHealth, &l2[i].MaxHealth, sizeof(float) });
        specs.push_back({ c.GPAttributeSetHealth + 0x68 + 0x08, &l2[i].BodyArmorAttr, sizeof(float) });
        specs.push_back({ c.GPAttributeSetHealth + 0x90 + 0x08, &l2[i].HelmetArmorAttr, sizeof(float) });
        if (mem::IsValidPointer(c.EquipedArmorInfoArray)) {
            const int armorCount = armor_data::ValidInfoCount(static_cast<int>(c.EquipedArmorInfoArray_Count));
            for (int index = 0; index < armorCount; ++index) {
                const uintptr_t item = c.EquipedArmorInfoArray + static_cast<uintptr_t>(index) * kArmorInfoSize;
                auto& slot = l2[i].armor[index];
                specs.push_back({ item + kArmorInfoType, &slot.type, sizeof(slot.type) });
                specs.push_back({ item + kArmorInfoItemID, &slot.id, sizeof(slot.id) });
                specs.push_back({ item + kArmorInfoArmorHP, &slot.hp, sizeof(slot.hp) });
                specs.push_back({ item + kArmorInfoLevel, &slot.level, sizeof(slot.level) });
            }
        }
        if (GamePositions::CurrentBuild()) {
            const uintptr_t equipmentInfoArray = l1[i].EquipmentInfoArray & 0xFFFFFFFFFFULL;
            const int equipmentInfoCount = armor_data::ValidInfoCount(l1[i].EquipmentInfoArrayCount);
            if (mem::IsValidPointer(equipmentInfoArray)) {
                const int helmetIndex = position_current::EquipmentSlotHelmet;
                const int armorIndex = position_current::EquipmentSlotBodyArmor;
                if (armor_data::HasInfoSlot(equipmentInfoCount, static_cast<size_t>(helmetIndex))) {
                    const uintptr_t item = equipmentInfoArray + static_cast<uintptr_t>(helmetIndex) *
                        position_current::EquipmentInfoStride;
                    specs.push_back({ item + position_current::EquipmentInfoItemIdOffset,
                                      &l2[i].equipmentHelmet.itemId, sizeof(l2[i].equipmentHelmet.itemId) });
                    specs.push_back({ item + position_current::EquipmentInfoDurabilityOffset,
                                      &l2[i].equipmentHelmet.durability, sizeof(l2[i].equipmentHelmet.durability) });
                }
                if (armor_data::HasInfoSlot(equipmentInfoCount, static_cast<size_t>(armorIndex))) {
                    const uintptr_t item = equipmentInfoArray + static_cast<uintptr_t>(armorIndex) *
                        position_current::EquipmentInfoStride;
                    specs.push_back({ item + position_current::EquipmentInfoItemIdOffset,
                                      &l2[i].equipmentArmor.itemId, sizeof(l2[i].equipmentArmor.itemId) });
                    specs.push_back({ item + position_current::EquipmentInfoDurabilityOffset,
                                      &l2[i].equipmentArmor.durability, sizeof(l2[i].equipmentArmor.durability) });
                }
            }
        }
    }
    mem::ReadBatch(specs.data(), specs.size());   // L2: 全部角色 1 批（慢字段 5Hz，IsAlive 仍 30Hz）

    for (size_t i = 0; i < n; ++i) {
        auto& c = list[i];
        const uint64_t key = c.Objaddr;
        c.IsAlive = l2[i].IsAlive;
        if (c.IsAlive == 2) {
            if (deadOut && key) deadOut->push_back(c);
            c.Objaddr = 0;
            if (key) g_slowCharCache.erase(key);
        }
        if (slowDue[i] && key && c.Objaddr) {
            auto oldIt = g_slowCharCache.find(key);
            float maxHealth = l2[i].MaxHealth;
            if (!(std::isfinite(maxHealth) && maxHealth > 0.01f) &&
                oldIt != g_slowCharCache.end()) {
                // Rejected transient scatter miss; keep last valid value.
                maxHealth = oldIt->second.MaxHealth;
            }
            SlowCharacterCache sc;
            sc.last = nowTick;
            sc.MaxHealth = maxHealth;
            if (!c.bIsAI) {
                if (l2[i].name[0]) c.PlayerNamePrivate = WstringToUTF8(l2[i].name);
                else if (oldIt != g_slowCharCache.end()) c.PlayerNamePrivate = oldIt->second.playerName;
                else c.PlayerNamePrivate.clear();
                sc.playerName = c.PlayerNamePrivate;
            }
            c.MaxHealth = maxHealth;
            const ArmorStats armor = ResolveArmorStats(static_cast<int>(c.EquipedArmorInfoArray_Count), l2[i].armor,
                l2[i].BodyArmorAttr, l2[i].HelmetArmorAttr);
            ArmorStats resolvedArmor = armor;
            if (GamePositions::CurrentBuild()) {
                PreferEquipmentSlot(resolvedArmor, l2[i].equipmentHelmet, true);
                PreferEquipmentSlot(resolvedArmor, l2[i].equipmentArmor, false);
            }
            c.EquipTarryType[0] = resolvedArmor.helmetType;
            c.EquipTarryType[1] = resolvedArmor.bodyType;
            c.EquipTarryLevel[0] = resolvedArmor.helmetLevel;
            c.EquipTarryLevel[1] = resolvedArmor.bodyLevel;
            c.ArmorHP[0] = resolvedArmor.helmetHp;
            c.ArmorHP[1] = resolvedArmor.bodyHp;
            sc.equipType[0] = c.EquipTarryType[0];
            sc.equipType[1] = c.EquipTarryType[1];
            sc.equipLevel[0] = c.EquipTarryLevel[0];
            sc.equipLevel[1] = c.EquipTarryLevel[1];
            sc.armorHP[0] = c.ArmorHP[0];
            sc.armorHP[1] = c.ArmorHP[1];
            if (g_slowCharCache.size() > 8192) g_slowCharCache.clear();
            g_slowCharCache[key] = std::move(sc);
        } else if (key && c.Objaddr) {
            auto it = g_slowCharCache.find(key);
            if (it != g_slowCharCache.end()) {
                c.MaxHealth = it->second.MaxHealth;
                c.EquipTarryType[0] = it->second.equipType[0];
                c.EquipTarryType[1] = it->second.equipType[1];
                c.EquipTarryLevel[0] = it->second.equipLevel[0];
                c.EquipTarryLevel[1] = it->second.equipLevel[1];
                c.ArmorHP[0] = it->second.armorHP[0];
                c.ArmorHP[1] = it->second.armorHP[1];
                if (!c.bIsAI) c.PlayerNamePrivate = it->second.playerName;
            }
        }
    }


}



void Character::Scatter_Prepare(VMMDLL_SCATTER_HANDLE Handle)
{
    // 第一阶段只向 scatter handle 登记地址，不等待返回。
    // 第二阶段 Scatter_Read 才消费结果，因此所有登记必须保持与当前 LOD 一致。
    const ScatterBlockLayout skelLayout = SkeletalFieldBlockLayout();
    const ScatterBlockLayout healthLayout = HealthFieldBlockLayout();
    const bool useSkelBlock = skelLayout.valid && mem::IsValidPointer(USkeletalMeshComponent);
    const bool useHealthBlock = healthLayout.valid && mem::IsValidPointer(GPAttributeSetHealth);

    // SkipDecode actors only read a small subset in Scatter_Read; preparing the
    // full field set for them wastes scatter slots (and driver batches on
    // ATK/QUIC). Select the decode LOD before preparing so this branch works.
    if (SkipDecode)
    {
        if (bIsAI || !BisMyTeam)
        {
            if (useSkelBlock)
            {
                mem::scatterPrep(Handle, USkeletalMeshComponent + skelLayout.base,
                                 static_cast<int>(skelLayout.size));
            }
            else
            {
                if (bIsAI)
                    mem::scatterPrep(Handle, USkeletalMeshComponent + Off.FActor, sizeof(FTransform));
                if (!BisMyTeam)
                {
                    mem::scatterPrep(Handle, USkeletalMeshComponent + Off.BoneArray, sizeof(uintptr_t));
                    mem::scatterPrep(Handle, USkeletalMeshComponent + Off.BoneArray + 0x10, sizeof(uintptr_t));
                }
            }
        }
        if (bIsAI)
        {
            if (useHealthBlock)
            {
                mem::scatterPrep(Handle, GPAttributeSetHealth + healthLayout.base,
                                 static_cast<int>(healthLayout.size));
            }
            else
            {
                mem::scatterPrep(Handle, GPAttributeSetHealth + Off.Health, sizeof(float));
                if (!BisMyTeam)
                {
                    mem::scatterPrep(Handle, GPAttributeSetHealth + Off.ImpendingDeathHealth, sizeof(float));
                    mem::scatterPrep(Handle, GPAttributeSetHealth + Off.IsAlive, sizeof(float));
                }
            }
        }
        if (!BisMyTeam)
        {
            mem::scatterPrep(Handle, CharacterMovement + Off.Velocity, sizeof(FVector));
        }
        return;
    }

    // Full real-time decode path.
    if (useSkelBlock)
    {
        mem::scatterPrep(Handle, USkeletalMeshComponent + skelLayout.base,
                         static_cast<int>(skelLayout.size));
    }
    else
    {
        mem::scatterPrep(Handle, USkeletalMeshComponent + Off.FActor, sizeof(FTransform));
        if (!BisMyTeam)
        {
            mem::scatterPrep(Handle, USkeletalMeshComponent + Off.BoneArray, sizeof(uintptr_t));
            mem::scatterPrep(Handle, USkeletalMeshComponent + Off.BoneArray + 0x10, sizeof(uintptr_t));
            mem::scatterPrep(Handle, USkeletalMeshComponent + Off.LastRenderTimeOnScreen, sizeof(float));
            mem::scatterPrep(Handle, USkeletalMeshComponent + Off.LastSubmitTime, sizeof(float));
        }
    }

    if (!bIsAI) {
        mem::scatterPrep(Handle, RootComponent + Off.RelativeRotation + 0x4, sizeof(float));//Yaw
    }

    if (useHealthBlock)
    {
        mem::scatterPrep(Handle, GPAttributeSetHealth + healthLayout.base,
                         static_cast<int>(healthLayout.size));
    }
    else
    {
        mem::scatterPrep(Handle, GPAttributeSetHealth + Off.Health, sizeof(float));//curhp
        if (!BisMyTeam)
        {
            mem::scatterPrep(Handle, GPAttributeSetHealth + Off.ImpendingDeathHealth, sizeof(float));//DeathHealth
            mem::scatterPrep(Handle, GPAttributeSetHealth + Off.IsAlive, sizeof(float));//IsAlive
        }
    }

    if (!BisMyTeam)
    {
        mem::scatterPrep(Handle, CharacterMovement + Off.Velocity, sizeof(FVector));//Velocity
        if (!bIsAI)
        {
            mem::scatterPrep(Handle, BlackBoard + Off.CurrentWeapon, sizeof(uintptr_t));
        }
    }
}

float Character::GetBulletSpeed() {
    // 弹速优先走链式读取一次获取武器开火配置；读取失败时由调用方使用安全默认值。
    FireRecoil = 0;
    if (atk_chain::Available() && mem::IsValidPointer(CurrentWeapon)) {
        atk_chain::Item items[2]{};
        atk_chain::Result results[2]{};
        float bulletSpeed = 0.0f;
        uintptr_t recoilObj = 0;
        items[0].baseAddress = CurrentWeapon;
        items[0].hopCount = 5;
        items[0].offsets[0] = static_cast<std::int64_t>(Off.UWeaponDataComponentFiring);
        items[0].offsets[1] = static_cast<std::int64_t>(Off.UGPWeaponFireRecoilBase);
        items[0].offsets[2] = static_cast<std::int64_t>(Off.UGPWeaponFuncComponentFiring);
        items[0].offsets[3] = static_cast<std::int64_t>(Off.UGPWeaponFireModeBase);
        items[0].offsets[4] = static_cast<std::int64_t>(Off.UGPWeaponFireModeParamsBase);
        items[0].finalOffset = static_cast<std::int64_t>(Off.BulletBaseParam);
        items[0].finalLength = sizeof(bulletSpeed);
        items[0].outputBuffer = &bulletSpeed;
        std::size_t count = 1;
        if (Off.FireShakeComponent && Off.FireShakeRecoil) {
            items[1].baseAddress = CurrentWeapon;
            items[1].hopCount = 1;
            items[1].offsets[0] = static_cast<std::int64_t>(Off.FireShakeComponent);
            items[1].finalOffset = static_cast<std::int64_t>(Off.FireShakeRecoil);
            items[1].finalLength = sizeof(recoilObj);
            items[1].outputBuffer = &recoilObj;
            count = 2;
        }
        if (atk_chain::ReadBatch(items, count, results) &&
            results[0].status == atk_chain::kStatusOk) {
            if (count > 1 && results[1].status == atk_chain::kStatusOk &&
                mem::IsValidPointer(recoilObj)) {
                FireRecoil = recoilObj;
            }
            return bulletSpeed;
        }
    }
    uintptr_t UWeaponDataComponentFiring = mem::ReadEx<uintptr_t>(CurrentWeapon + Off.UWeaponDataComponentFiring) & 0xFFFFFFFFFFULL;
    uintptr_t UGPWeaponFireRecoilBase = mem::ReadEx<uintptr_t>(UWeaponDataComponentFiring + Off.UGPWeaponFireRecoilBase) & 0xFFFFFFFFFFULL;
    uintptr_t UGPWeaponFuncComponentFiring = mem::ReadEx<uintptr_t>(UGPWeaponFireRecoilBase + Off.UGPWeaponFuncComponentFiring) & 0xFFFFFFFFFFULL;
    uintptr_t UGPWeaponFireModeBase = mem::ReadEx<uintptr_t>(UGPWeaponFuncComponentFiring + Off.UGPWeaponFireModeBase) & 0xFFFFFFFFFFULL;
    uintptr_t UGPWeaponFireModeParamsBase = mem::ReadEx<uintptr_t>(UGPWeaponFireModeBase + Off.UGPWeaponFireModeParamsBase) & 0xFFFFFFFFFFULL;

    // 后坐力组件链（新 SDK / 当前 build 实测）：
    // WeaponBase + 0xBD0 -> WeaponFuncComponentFireShake
    //     + 0x978 -> WeaponFireRecoilDFM
    // TargetRotation(Vector2D{X=Yaw,Y:Pitch}) ?? WeaponFireRecoilDFM + 0x1C40?
    // 由 Read.cpp 分散读取后换算为 FRotator Recoil（单发后坐力预告偏移，不是累计值）。
    FireRecoil = 0;
    if (Off.FireShakeComponent && Off.FireShakeRecoil)
    {
        const uintptr_t fireShake = mem::ReadEx<uintptr_t>(CurrentWeapon + Off.FireShakeComponent) & 0xFFFFFFFFFFULL;
        if (mem::IsValidPointer(fireShake))
        {
            const uintptr_t recoilObj = mem::ReadEx<uintptr_t>(fireShake + Off.FireShakeRecoil) & 0xFFFFFFFFFFULL;
            if (mem::IsValidPointer(recoilObj)) FireRecoil = recoilObj;
        }
    }
    return mem::ReadEx<float>(UGPWeaponFireModeParamsBase + Off.BulletBaseParam);
}

// WeaponID / WeaponPartNodes / CurrentModularWeaponDesc live within ~0x280
// bytes of each other. Reading one contiguous block is a single scatter item
// per player instead of three, which matters on ATK/QUIC where item count
// drives the number of driver batches.
static bool WeaponFieldBlockLayout(uint64_t& base, size_t& size) {
    const uint64_t a = Off.WeaponID;
    const uint64_t b = Off.WeaponPartNodes;
    const uint64_t c = Off.CurrentModularWeaponDesc;
    if (!a || !b || !c) return false;
    uint64_t lo = a < b ? a : b;
    if (c < lo) lo = c;
    uint64_t hi = a > b ? a : b;
    if (c > hi) hi = c;
    if (hi > UINT64_MAX - sizeof(uint64_t)) return false;
    hi += sizeof(uint64_t);
    if (hi <= lo || hi - lo > 1024) return false;
    base = lo;
    size = static_cast<size_t>(hi - lo);
    return true;
}

bool Character::Bone_Prepare(VMMDLL_SCATTER_HANDLE Handle) {
    // 把武器描述与骨骼数组交给同一批 scatter 请求；
    // 返回值表示是否成功登记了至少一个可读源。
    bool prepared = false;
    if (!bIsAI && !BisMyTeam)
    {
        uint64_t weaponBase = 0;
        size_t weaponSize = 0;
        if (WeaponFieldBlockLayout(weaponBase, weaponSize) &&
            mem::IsValidPointer(CurrentWeapon)) {
            mem::scatterPrep(Handle, CurrentWeapon + weaponBase,
                             static_cast<int>(weaponSize));
        } else {
            mem::scatterPrep(Handle, CurrentWeapon + Off.WeaponID, sizeof(uint64_t));//武器id
            mem::scatterPrep(Handle, CurrentWeapon + Off.WeaponPartNodes, sizeof(uintptr_t));//武器部件链表(首元素ItemID=武器ID)
            mem::scatterPrep(Handle, CurrentWeapon + Off.CurrentModularWeaponDesc, sizeof(uintptr_t));//武器描述
        }
    }

    if (!BisMyTeam)
    {
        // Read the whole 64-bone table (0xC00 bytes) as one scatter item per
        // character instead of 19 separate items. On ATK remote QUIC, the
        // driver scatter limit is 64 items per batch: 1 item/char keeps 20+
        // characters in a single round trip, while 19 items/char split every
        // 3 characters into another QUIC request.
        if (mem::IsValidPointer(BoneArray)) {
            mem::scatterPrep(Handle, BoneArray, static_cast<int>(sizeof(FTransform) * 64));
            prepared = true;
        }
    }
    return prepared;
}


FVector Character::GetVelocity(FVector Pos, FVector Location, FLOAT BulletSpeed) {
    // 子弹速度读取失败/非法时不能做飞行时间预判，否则 FlyTime 变成 inf/NaN，
    // 会把瞄准坐标污染成 NaN，导致输入被直接丢弃，目标跟踪输出不再更新。
    if (!std::isfinite(BulletSpeed) || BulletSpeed <= 1.0f) BulletSpeed = 80000.0f;
    const FLOAT Distance = Pos.Distance(Location);
    const FLOAT FlyTime = Distance / BulletSpeed;
    if (!std::isfinite(FlyTime) || FlyTime < 0.0f || FlyTime > 5.0f) return Pos;
    constexpr float kLeadScale = 1.15f;
    FVector Vel = {
        Pos.X + Velocity.X * FlyTime * kLeadScale,
        Pos.Y + Velocity.Y * FlyTime * kLeadScale,
        Pos.Z + (Velocity.Z * FlyTime * kLeadScale) + (230.f * FlyTime * FlyTime)
    };
    if (!std::isfinite(Vel.X) || !std::isfinite(Vel.Y) || !std::isfinite(Vel.Z)) return Pos;
    return Vel;
}

void Character::GetPlayerName()
{
    wchar_t Name[18] = { '\0' };
    uintptr_t addr = mem::ReadEx<uintptr_t>(APlayerState + Off.PlayerNamePrivate) & 0xFFFFFFFFFFULL;
    mem::Readdata(addr, &Name, sizeof(Name));
    PlayerNamePrivate = WstringToUTF8(Name);
}

std::string Character::GetAIName(uint8_t id)
{
    if (EAICharacterTag.find(id) != EAICharacterTag.end()) {
        return EAICharacterTag[id];
    }
    else {
        return "AI";
    }
}

void Pickup::UpPickupData()
{
    // 拾取物更新包含两步：先解析实例位置和物品行，再把行数据展开为名称与价值。
    // 无效对象地址会被清零，防止后续循环继续请求已失效的指针。
    if (GamePositions::CurrentBuild()) {
        if (!mem::IsValidPointer(Objaddr)) {
            Objaddr = 0;
            return;
        }
        FDFMCommonItemRow = mem::ReadEx<uintptr_t>(Objaddr + position_current::PickupItemRowOffset);
        ItemCount = mem::ReadEx<uint32_t>(Objaddr + position_current::PickupItemInfoOffset + position_current::InventoryItemCountOffset);
        if (!ItemCount) ItemCount = 1;
        GamePositions::ReadActor(Objaddr, RelativeLocation);
        UpItemRow(FDFMCommonItemRow, Objaddr + position_current::PickupItemInfoOffset);
        return;
    }

    FDFMCommonItemRow = mem::ReadEx<uintptr_t>(Objaddr + Off.FDFMCommonItemRow);
    GamePositions::ReadActor(Objaddr, RelativeLocation);
}

void Pickup::UpItemRow(uint64_t FDFMCommonItemRow, uint64_t inventoryItemInfo)
{
    // 物品行与背包实例可能来自不同版本布局；当前构建先校验物品 ID 与实例归属，
    // 不通过时丢弃该条目，避免用错位数据覆盖缓存中的已知物品。
    if (GamePositions::CurrentBuild()) {
        if (inventoryItemInfo) {
            const uint32_t category = mem::ReadEx<uint32_t>(inventoryItemInfo + position_current::InventoryItemIdCategoryOffset);
            const uint32_t sequence = mem::ReadEx<uint32_t>(inventoryItemInfo + position_current::InventoryItemIdSequenceOffset);
            if (category == 0 || sequence >= 10000u) {
                Objaddr = 0;
                return;
            }
            if (mem::IsValidPointer(Objaddr) &&
                inventoryItemInfo == Objaddr + position_current::PickupItemInfoOffset) {
                const uint64_t inventoryGid = mem::ReadEx<uint64_t>(Objaddr + position_current::PickupInventoryGidOffset);
                const uint64_t itemGid = mem::ReadEx<uint64_t>(inventoryItemInfo + position_current::InventoryItemGidOffset);
                if (inventoryGid == 0 || itemGid == 0 || itemGid != inventoryGid) {
                    Objaddr = 0;
                    return;
                }
            }
            ItemID = std::to_string(static_cast<uint64_t>(category) * 10000ULL + sequence);
            ItemCount = mem::ReadEx<uint32_t>(inventoryItemInfo + position_current::InventoryItemCountOffset);
            if (!ItemCount) ItemCount = 1;
        }
        if (ItemID.empty()) {
            Objaddr = 0;
            return;
        }

        const Item itemData = GetItemData(ItemID, ItemMap);
        Name = itemData.ItemName;
        Image = itemData.ItemImage;
        Quality = itemData.Quality;
        InitialGuidePrice = itemData.InitialGuidePrice;
        if (Name == u8"未录入") Name += ItemID;

        const uint64_t resolvedRow = GamePositions::ResolveProtectedPointer(
            FDFMCommonItemRow,
            [](uint64_t row) {
                int32_t quality = 0;
                int32_t price = 0;
                if (!mem::Read(row + position_current::ItemRowQualityOffset, &quality, sizeof(quality)) ||
                    !mem::Read(row + position_current::ItemRowInitialGuidePriceOffset, &price, sizeof(price))) return false;
                return quality >= 1 && quality <= 6 && price >= 0 && price <= 1000000000;
            });
        FDFMCommonItemRow = resolvedRow;
        if (resolvedRow) {
            const int32_t rowQuality = mem::ReadEx<int32_t>(resolvedRow + position_current::ItemRowQualityOffset);
            const int32_t rowPrice = mem::ReadEx<int32_t>(resolvedRow + position_current::ItemRowInitialGuidePriceOffset);
            if (rowQuality >= 1 && rowQuality <= 6) Quality = rowQuality;
            if (rowPrice >= 0 && rowPrice <= 1000000000) InitialGuidePrice = rowPrice;
        }
        return;
    }

    ItemID = GetFname(mem::ReadEx<int>(FDFMCommonItemRow + 0x10));
    if (ItemID != "None" && ItemID.length() <= 15)
    {
        Item RET = GetItemData(ItemID, ItemMap);
        Quality = RET.Quality;
        Image = RET.ItemImage;
        Name = RET.ItemName;
        InitialGuidePrice = mem::ReadEx<DWORD>(FDFMCommonItemRow + Off.InitialGuidePrice);
        if (Name == u8"未录入")
        {
            Quality = mem::ReadEx<DWORD>(FDFMCommonItemRow + Off.Quality);
            Name += ItemID;
        }


        //if (Image == NULL) // 如果图片为空
        //{
        //    // 1. 定义图片存储路径（程序目录下的NewImage文件夹）
        //    std::string folderPath = "NewImage";

        //    // 2. 检查文件夹是否存在，不存在则创建
        //    if (!std::filesystem::exists(folderPath))
        //    {
        //        std::filesystem::create_directory(folderPath);
        //    }
        //    // 3. 构造完整图片路径（如：NewImage/12345.png）
        //    std::string imagePath = folderPath + "/" + "A" + ItemID + ".png";

        //    // 4. 如果图片不存在本地
        //    if (!std::filesystem::exists(imagePath))
        //    {
        //        // 构造QQ服务器图片URL
        //        std::string url = "https://playerhub.df.qq.com/playerhub/60004/object/p_" + ItemID + ".png";

        //        // 使用WinINet下载图片
        //        HINTERNET hInternet = InternetOpenA("DF_Image_Downloader", INTERNET_OPEN_TYPE_DIRECT, NULL, NULL, 0);
        //        if (hInternet)
        //        {
        //            HINTERNET hUrl = InternetOpenUrlA(hInternet, url.c_str(), NULL, 0, INTERNET_FLAG_RELOAD, 0);
        //            if (hUrl)
        //            {
        //                // 创建本地图片文件
        //                HANDLE hFile = CreateFileA(imagePath.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        //                if (hFile != INVALID_HANDLE_VALUE)
        //                {
        //                    BYTE buffer[1024];
        //                    DWORD bytesRead;

        //                    // 从网络读取数据并写入文件
        //                    while (InternetReadFile(hUrl, buffer, sizeof(buffer), &bytesRead) && bytesRead > 0)
        //                    {
        //                        DWORD bytesWritten;
        //                        WriteFile(hFile, buffer, bytesRead, &bytesWritten, NULL);
        //                    }
        //                    CloseHandle(hFile);
        //                    std::cout << "下载成功: " << ItemID << ".png" << std::endl;
        //                }
        //                InternetCloseHandle(hUrl);
        //            }
        //            InternetCloseHandle(hInternet);
        //        }
        //    }
        //}

    }
    else {
        this->Objaddr = 0;
    }
}

void Box::UpBoxData() {
    // 容器位置独立读取；内部物品列表和开启状态由 ScatterBoxData 按需补充。
    GamePositions::ReadActor(Objaddr, RelativeLocation);
}

static bool ScatterPositionInvalid(const FVector& p) {
    // 世界原点附近的小坐标和超大坐标通常意味着未初始化、错位或解码失败。
    return !std::isfinite(p.X) || !std::isfinite(p.Y) || !std::isfinite(p.Z) ||
           std::fabs(p.X) > 1.0e6f || std::fabs(p.Y) > 1.0e6f ||
           (std::fabs(p.X) < 1.f && std::fabs(p.Y) < 1.f);
}

static bool FetchBoundsPosition(std::uint64_t meshComponent, std::uint64_t objaddr,
                                FVector& out) {
    if (!objaddr || !meshComponent) return false;
    const float bx = mem::ReadEx<float>(meshComponent + 0x8F8);
    const float by = mem::ReadEx<float>(meshComponent + 0x8FC);
    const float bz = mem::ReadEx<float>(meshComponent + 0x900);
    if (std::isfinite(bx) && std::isfinite(by) && std::isfinite(bz) &&
        std::fabs(bx) < 1.0e6f && std::fabs(by) < 1.0e6f &&
        std::fabs(bz) < 5.0e5f &&
        (std::fabs(bx) >= 1.f || std::fabs(by) >= 1.f)) {
        float ox = 0.f, oy = 0.f, oz = 0.f;
        GamePositions::WorldOrigin(ox, oy, oz);
        out = FVector(bx - ox, by - oy, bz - oz);
        return true;
    }
    return false;
}

namespace {
constexpr std::size_t kPositionDecodeWorkerCount = 4u;

void DecodeOneCharacterPosition(const CharacterDecodeTask& task,
                                CharacterDecodeResult& result) {
    result = CharacterDecodeResult{};
    result.ran = true;
    bool meshOk = false;
    bool haveMeshZ = false;
    float meshZ = 0.f;
    FVector position{};

    // 1) Mesh component decode. A valid X/Y result skips RootComponent.
    if (task.meshComponent != 0) {
        FVector dec{};
        if (GamePositions::ReadMeshComponent(task.meshComponent, dec)) {
            if (ScatterDecodedMeshFiniteInBounds(dec)) {
                if (ScatterDecodedMeshStrongXY(dec)) {
                    position = dec;
                    meshOk = true;
                } else if (!haveMeshZ) {
                    haveMeshZ = true;
                    meshZ = dec.Z;
                }
            }
        }
    }
    // 2) RootComponent fallback (also accepts a Z-only decode).
    if (!meshOk && task.rootComponent != 0) {
        FVector rp2{};
        if (GamePositions::ReadComponent(task.rootComponent, rp2)) {
            position = rp2;
            if (haveMeshZ) position.Z = meshZ;
            meshOk = true;
        }
    }
    // 3) Replicated location covers remote pawns whose C2W X/Y are zeroed.
    if (!meshOk && task.actor != 0 && !task.bIsAI) {
        result.triedReplicated = true;
        FVector replicated{};
        if (ReadReplicatedLocation(task.actor, replicated)) {
            position = replicated;
            if (haveMeshZ) position.Z = meshZ;
            meshOk = true;
        }
    }
    // 4) CachedWorldSpaceBounds is the last live source.
    if (!meshOk) {
        FVector fb{};
        if (FetchBoundsPosition(task.meshComponent, task.actor, fb)) {
            position = fb;
            if (haveMeshZ) position.Z = meshZ;
            meshOk = true;
        }
    }
    // 5) A root decode can return an invalid position; retry the replicated
    //    source once, matching Scatter_Read's posInvalid branch.
    if (meshOk && ScatterPositionInvalid(position) && task.actor != 0 &&
        !result.triedReplicated) {
        result.triedReplicated = true;
        FVector replicated{};
        if (ReadReplicatedLocation(task.actor, replicated)) {
            position = replicated;
            if (haveMeshZ) position.Z = meshZ;
        }
    }
    result.resolved = meshOk;
    result.haveMeshZ = haveMeshZ;
    result.meshZ = meshZ;
    result.position = position;
}

class PositionDecodePool {
public:
    PositionDecodePool() {
        workers_.reserve(kPositionDecodeWorkerCount);
        for (std::size_t i = 0; i < kPositionDecodeWorkerCount; ++i) {
            try {
                workers_.emplace_back([this]() { WorkerLoop(); });
            } catch (...) {
                break;
            }
        }
        workerCount_ = workers_.size();
    }

    // The pool is intentionally leaked (see SharedPositionDecodePool): a
    // worker blocked inside a slow/remote read must never block process exit
    // in a static destructor join.
    ~PositionDecodePool() = default;

    PositionDecodePool(const PositionDecodePool&) = delete;
    PositionDecodePool& operator=(const PositionDecodePool&) = delete;

    void Run(const std::vector<CharacterDecodeTask>& tasks,
             std::vector<CharacterDecodeResult>& results) {
        if (results.size() < tasks.size()) results.resize(tasks.size());
        for (std::size_t i = 0; i < tasks.size(); ++i) {
            results[i] = CharacterDecodeResult{};
        }
        if (tasks.empty()) return;
        bool any = false;
        for (const auto& task : tasks) {
            if (task.needDecode) {
                any = true;
                break;
            }
        }
        if (!any) return;
        if (workerCount_ == 0) {
            for (std::size_t i = 0; i < tasks.size(); ++i) {
                if (tasks[i].needDecode) {
                    try {
                        DecodeOneCharacterPosition(tasks[i], results[i]);
                    } catch (...) {
                        results[i] = CharacterDecodeResult{};
                        results[i].ran = true;
                        results[i].triedReplicated = true;
                    }
                }
            }
            return;
        }

        std::lock_guard<std::mutex> runLock(runMutex_);
        std::shared_ptr<DecodeJob> job;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            active_.reset();
            job = std::make_shared<DecodeJob>();
            job->id = ++nextJobId_;
            job->tasks = tasks;
            job->results.resize(tasks.size());
            job->remainingWorkers = workerCount_;
            active_ = job;
            cv_.notify_all();
        }

        // Wait for the whole batch before returning. A short timeout here used
        // to discard completed work and hand back unresolved results every
        // frame when remote/ATK decodes took longer than the budget, which
        // left every encrypted player without a position (all overlay markers vanished).
        // Blocking matches the previous inline decode behavior while the four
        // workers still split the players in parallel.
        const auto waitStart = std::chrono::steady_clock::now();
        std::unique_lock<std::mutex> lock(mutex_);
        doneCv_.wait(lock, [&job]() { return job->finished; });
        const auto waitMs = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - waitStart).count();
        if (waitMs >= 500) {
            const auto now = std::chrono::steady_clock::now();
            if (now - lastTimeoutLog_ >= std::chrono::seconds(2)) {
                lastTimeoutLog_ = now;
                fprintf(stderr, "[PositionPool] slow decode batch took %lldms (job=%llu)\n",
                        static_cast<long long>(waitMs),
                        static_cast<unsigned long long>(job->id));
            }
        }
        // All workers decremented remainingWorkers before setting finished;
        // their writes to job->results happen-before this lock acquisition.
        results = std::move(job->results);
        active_.reset();
    }

private:
    struct DecodeJob {
        std::uint64_t id = 0u;
        std::vector<CharacterDecodeTask> tasks;
        std::vector<CharacterDecodeResult> results;
        std::atomic<std::size_t> nextIndex{ 0u };
        std::size_t remainingWorkers = 0u;
        bool finished = false;
    };

    void WorkerLoop() {
        std::uint64_t lastJobId = 0u;
        for (;;) {
            std::shared_ptr<DecodeJob> job;
            {
                std::unique_lock<std::mutex> lock(mutex_);
                cv_.wait(lock, [this, lastJobId]() {
                    return stop_ || (active_ && active_->id != lastJobId);
                });
                if (stop_) return;
                job = active_;
                lastJobId = job->id;
            }
            const std::size_t count = job->tasks.size();
            for (;;) {
                const std::size_t idx =
                    job->nextIndex.fetch_add(1u, std::memory_order_relaxed);
                if (idx >= count) break;
                if (!job->tasks[idx].needDecode) continue;
                try {
                    DecodeOneCharacterPosition(job->tasks[idx], job->results[idx]);
                } catch (...) {
                    job->results[idx] = CharacterDecodeResult{};
                    job->results[idx].ran = true;
                    job->results[idx].triedReplicated = true;
                }
            }
            {
                std::lock_guard<std::mutex> lock(mutex_);
                if (job->remainingWorkers > 0u) --job->remainingWorkers;
                if (job->remainingWorkers == 0u) {
                    job->finished = true;
                    doneCv_.notify_all();
                }
            }
        }
    }

    std::mutex runMutex_;
    std::mutex mutex_;
    std::condition_variable cv_;
    std::condition_variable doneCv_;
    std::vector<std::thread> workers_;
    std::size_t workerCount_ = 0u;
    std::shared_ptr<DecodeJob> active_;
    std::uint64_t nextJobId_ = 0u;
    std::chrono::steady_clock::time_point lastTimeoutLog_{};
    bool stop_ = false;
};

PositionDecodePool& SharedPositionDecodePool() {
    // Leak on purpose: never join potentially backend-blocked workers during
    // static destruction/process shutdown.
    static PositionDecodePool* pool = new PositionDecodePool();
    return *pool;
}
}  // namespace

void DecodeCharacterPositions(const std::vector<CharacterDecodeTask>& tasks,
                              std::vector<CharacterDecodeResult>& results) {
    // 共享工作池复用线程及其 thread_local 缓存；一批任务必须等待全部完成后再返回，
    // 但结果只写回调用线程提供的 results，避免工作线程直接改共享 Character。
    SharedPositionDecodePool().Run(tasks, results);
}

CharacterDecodeTask Character::PreparePositionDecode(VMMDLL_SCATTER_HANDLE Handle) const {
    // 只收集本角色已通过批次读取拿到的组件指针，不在这里执行昂贵的坐标解密。
    CharacterDecodeTask task{};
    if (SkipDecode || !GamePositions::CurrentBuild()) return task;
    const ScatterBlockLayout skelLayout = SkeletalFieldBlockLayout();
    const bool useSkelBlock = skelLayout.valid && mem::IsValidPointer(USkeletalMeshComponent);
    FTransform rawXf{};
    bool rawReadOk = false;
    if (useSkelBlock) {
        std::uint8_t skelBuf[1600]{};
        DWORD got = 0;
        mem::scatterRead(Handle, USkeletalMeshComponent + skelLayout.base,
                         static_cast<DWORD>(skelLayout.size), skelBuf, &got);
        if (got == skelLayout.size &&
            ExtractScatterBlockField(skelBuf, skelLayout.size, skelLayout.base,
                                     Off.FActor, &rawXf, sizeof(rawXf))) {
            rawReadOk = true;
        }
    } else {
        DWORD bytesRead = 0;
        mem::scatterRead(Handle, USkeletalMeshComponent + Off.FActor, sizeof(FTransform),
                         reinterpret_cast<PBYTE>(&rawXf), &bytesRead);
        rawReadOk = bytesRead == sizeof(FTransform);
    }
    const bool rawXfOk = rawReadOk && ScatterRawXfFinite(rawXf);
    if (rawXfOk && ScatterRawXfC2WSane(rawXf)) return task;
    task.needDecode = true;
    task.meshComponent = USkeletalMeshComponent;
    task.rootComponent = RootComponent;
    task.actor = Objaddr;
    task.bIsAI = bIsAI;
    return task;
}

void Character::Scatter_Read(VMMDLL_SCATTER_HANDLE Handle, bool haveCachedSpatial,
                             const CharacterDecodeResult* predecoded)
{
    // 解析分散读取结果时优先保留上一帧缓存，并用实时源按优先级逐级回退；
    // 任何失败读取都不能直接把已经有效的坐标或血量字段覆盖成零。
    DWORD bytesRead = 0;
    const ScatterBlockLayout skelLayout = SkeletalFieldBlockLayout();
    const ScatterBlockLayout healthLayout = HealthFieldBlockLayout();
    const bool useSkelBlock = skelLayout.valid && mem::IsValidPointer(USkeletalMeshComponent);
    const bool useHealthBlock = healthLayout.valid && mem::IsValidPointer(GPAttributeSetHealth);
    std::uint8_t skelBuf[1600]{};
    std::uint8_t healthBuf[512]{};
    bool skelLoaded = false, skelOk = false;
    bool healthLoaded = false, healthOk = false;
    auto loadSkel = [&]() -> bool {
        if (skelLoaded) return skelOk;
        skelLoaded = true;
        if (!useSkelBlock) return false;
        DWORD got = 0;
        mem::scatterRead(Handle, USkeletalMeshComponent + skelLayout.base,
                         static_cast<DWORD>(skelLayout.size), skelBuf, &got);
        skelOk = got == skelLayout.size;
        return skelOk;
    };
    auto loadHealth = [&]() -> bool {
        if (healthLoaded) return healthOk;
        healthLoaded = true;
        if (!useHealthBlock) return false;
        DWORD got = 0;
        mem::scatterRead(Handle, GPAttributeSetHealth + healthLayout.base,
                         static_cast<DWORD>(healthLayout.size), healthBuf, &got);
        healthOk = got == healthLayout.size;
        return healthOk;
    };
    // Caller (Read.cpp LOD cache) restores the last good spatial snapshot into
    // FActor / RotationYaw before this call. Keep it as the fallback when this
    // frame's scatter read or mesh decode misses: switching to root/bounds
    // mid-stream moves the entity vertically by ~86 cm and flickers.
    const bool cachedUsable = haveCachedSpatial &&
        std::isfinite(FActor.Translation.X) && std::isfinite(FActor.Translation.Y) &&
        std::isfinite(FActor.Translation.Z) &&
        (std::fabs(FActor.Translation.X) >= 1.f || std::fabs(FActor.Translation.Y) >= 1.f ||
         std::fabs(FActor.Translation.Z) >= 1.f) &&
        std::fabs(FActor.Translation.X) < 1.0e6f && std::fabs(FActor.Translation.Y) < 1.0e6f &&
        std::fabs(FActor.Translation.Z) < 5.0e5f;

    // CachedWorldSpaceBounds is only a last-resort live source: off-screen /
    // occluded characters stop rendering and the bounds freeze at the last
    // rendered position, while RootComponent and replicated movement keep
    // updating. Keep it after those two and before the cached snapshot.
    auto fetchBoundsPos = [&](FVector& out) -> bool {
        return FetchBoundsPosition(USkeletalMeshComponent, Objaddr, out);
    };
    // Live fallback used by the SkipDecode path (a skipped character has no
    // fresh snapshot): replicated movement first, stale bounds last.
    auto fetchFallbackPos = [&](FVector& out) -> bool {
        if (!Objaddr) return false;
        if (!bIsAI) {
            FVector repl;
            if (ReadReplicatedLocation(Objaddr, repl)) { out = repl; return true; }
        }
        return fetchBoundsPos(out);
    };
    if (SkipDecode) {
        if (bIsAI) {
            if (useSkelBlock) {
                if (loadSkel()) {
                    FTransform xf{};
                    if (ExtractScatterBlockField(skelBuf, skelLayout.size, skelLayout.base,
                                                 Off.FActor, &xf, sizeof(xf))) {
                        FActor = xf;
                    }
                }
            } else {
                mem::scatterRead(Handle, USkeletalMeshComponent + Off.FActor, sizeof(FTransform), (PBYTE)&FActor, &bytesRead);
            }
            if (useHealthBlock) {
                if (loadHealth()) {
                    float hp = 0.f;
                    if (ExtractScatterBlockField(healthBuf, healthLayout.size, healthLayout.base,
                                                 Off.Health, &hp, sizeof(hp))) {
                        CurHealth = hp;
                    }
                }
            } else {
                mem::scatterRead(Handle, GPAttributeSetHealth + Off.Health, sizeof(FLOAT), (PBYTE)&CurHealth, &bytesRead);
            }
            if (!BisMyTeam) {
                if (useHealthBlock) {
                    if (loadHealth()) {
                        float dh = 0.f, alive = 0.f;
                        if (ExtractScatterBlockField(healthBuf, healthLayout.size, healthLayout.base,
                                                     Off.ImpendingDeathHealth, &dh, sizeof(dh))) DeathHealth = dh;
                        if (ExtractScatterBlockField(healthBuf, healthLayout.size, healthLayout.base,
                                                     Off.IsAlive, &alive, sizeof(alive))) IsAlive = alive;
                    }
                } else {
                    mem::scatterRead(Handle, GPAttributeSetHealth + Off.ImpendingDeathHealth, sizeof(FLOAT), (PBYTE)&DeathHealth, &bytesRead);
                    mem::scatterRead(Handle, GPAttributeSetHealth + Off.IsAlive, sizeof(FLOAT), (PBYTE)&IsAlive, &bytesRead);
                }
            }
        }
        if (!BisMyTeam) {
            // LOD SkipDecode (AI / budget-skipped players) still needs fresh velocity for aim prediction.
            FVector velocityRead{};
            DWORD velocityBytes = 0;
            mem::scatterRead(Handle, CharacterMovement + Off.Velocity, sizeof(FVector), (PBYTE)&velocityRead, &velocityBytes);
            if (velocityBytes == sizeof(FVector) &&
                std::isfinite(velocityRead.X) && std::isfinite(velocityRead.Y) && std::isfinite(velocityRead.Z)) {
                Velocity = velocityRead;
            }
            if (useSkelBlock) {
                if (loadSkel()) {
                    uint64_t ba = 0, bb = 0;
                    const bool okA = ExtractScatterBlockField(skelBuf, skelLayout.size, skelLayout.base,
                                                              Off.BoneArray, &ba, sizeof(ba));
                    const bool okB = ExtractScatterBlockField(skelBuf, skelLayout.size, skelLayout.base,
                                                              Off.BoneArray + 0x10, &bb, sizeof(bb));
                    if (okA || okB) BoneArray = ba != 0 ? ba : bb;
                }
            } else {
                mem::scatterRead(Handle, USkeletalMeshComponent + Off.BoneArray, sizeof(uintptr_t), (PBYTE)&BoneArray, &bytesRead);
                mem::scatterRead(Handle, USkeletalMeshComponent + Off.BoneArray + 0x10, sizeof(uintptr_t), (PBYTE)&BoneArrayB, &bytesRead);
                BoneArray = BoneArray != 0 ? BoneArray : BoneArrayB;
            }
            BoneArray &= 0xFFFFFFFFFFULL;
        }
        PositionValid = std::isfinite(FActor.Translation.X) && std::isfinite(FActor.Translation.Y) && std::isfinite(FActor.Translation.Z) &&
            (FActor.Translation.X != 0 || FActor.Translation.Y != 0 || FActor.Translation.Z != 0);
        if (PositionValid) {
            RelativeLocation = FActor.Translation;
        } else {
            FVector fb;
            if (fetchFallbackPos(fb)) {
                FActor.Translation = fb;
                RelativeLocation = fb;
                PositionValid = true;
            }
        }
        if (Objaddr) {
            {
                std::lock_guard<std::mutex> lk(g_charCacheMutex);
                auto _ih=g_healthCache.find(Objaddr); if(_ih!=g_healthCache.end()) CurHealth=_ih->second;
                auto _ia=g_aliveCache.find(Objaddr);  if(_ia!=g_aliveCache.end()) IsAlive=_ia->second;
                auto _id=g_deathCache.find(Objaddr);  if(_id!=g_deathCache.end()) DeathHealth=_id->second;
            }
        }
        // Skipped teammates have no live health read this frame: use the last
        // known value, then MaxHealth as a first-seen fallback.
        if (!std::isfinite(CurHealth) || CurHealth < 0.f || (CurHealth == 0.f && IsAlive != 2.f)) {
            if (std::isfinite(MaxHealth) && MaxHealth > 0.01f) CurHealth = MaxHealth;
        }
        return;
    }

    // Read the raw transform into a temporary: a failed/short scatter read must
    // not wipe the cached transform already restored into FActor.
    FTransform rawXf{};
    bool rawReadOk = false;
    if (useSkelBlock) {
        if (loadSkel() && ExtractScatterBlockField(skelBuf, skelLayout.size, skelLayout.base,
                                                   Off.FActor, &rawXf, sizeof(rawXf))) {
            rawReadOk = true;
        }
    } else {
        mem::scatterRead(Handle, USkeletalMeshComponent + Off.FActor, sizeof(FTransform), (PBYTE)&rawXf, &bytesRead);
        rawReadOk = bytesRead == sizeof(FTransform);
    }
    const bool rawXfOk = rawReadOk && ScatterRawXfFinite(rawXf);
    if (rawXfOk) {
        FActor.Rotation = rawXf.Rotation;
        FActor.Scale3D = rawXf.Scale3D;
    }
    PositionValid = rawXfOk;
    if (GamePositions::CurrentBuild()) {
        FVector position;
        const bool c2wSane = rawXfOk && ScatterRawXfC2WSane(rawXf);
        const bool hasPredecode = predecoded && predecoded->ran;
        bool meshOk = false;
        bool haveMeshZ = false;
        bool triedReplicated = false;
        float meshZ = 0.f;
        if (c2wSane) {
            FActor.Translation = rawXf.Translation;
            position = rawXf.Translation;
            meshOk = true;
        } else if (hasPredecode) {
            // The persistent pool resolved all live sources for this player in
            // parallel with other players. Only per-character cached/raw
            // fallback remains on this thread.
            meshOk = predecoded->resolved;
            haveMeshZ = predecoded->haveMeshZ;
            meshZ = predecoded->meshZ;
            triedReplicated = predecoded->triedReplicated;
            position = predecoded->position;
        } else {
            // Inline fallback if the predecode pass did not run (e.g. a caller
            // invokes Scatter_Read directly). Priority: every live source
            // before the cached snapshot.
            FVector dec;
            if (GamePositions::ReadMeshComponent(USkeletalMeshComponent, dec)) {
                if (ScatterDecodedMeshFiniteInBounds(dec)) {
                    if (ScatterDecodedMeshStrongXY(dec)) {
                        position = dec;
                        meshOk = true;
                    } else if (!haveMeshZ) {
                        haveMeshZ = true;
                        meshZ = dec.Z;
                    }
                }
            }
            if (!meshOk && RootComponent) {
                FVector rp2;
                if (GamePositions::ReadComponent(RootComponent, rp2)) {
                    position = rp2;
                    if (haveMeshZ) position.Z = meshZ;
                    meshOk = true;
                }
            }
            if (!meshOk && Objaddr && !bIsAI) {
                triedReplicated = true;
                FVector replicated;
                if (ReadReplicatedLocation(Objaddr, replicated)) {
                    position = replicated;
                    if (haveMeshZ) position.Z = meshZ;
                    meshOk = true;
                }
            }
            if (!meshOk) {
                FVector fb;
                if (fetchBoundsPos(fb)) {
                    position = fb;
                    if (haveMeshZ) position.Z = meshZ;
                    meshOk = true;
                }
            }
        }
        if (!meshOk && cachedUsable) {
            // Every live source missed this frame: hold the last good snapshot.
            position = FActor.Translation;
            if (haveMeshZ) position.Z = meshZ;
            meshOk = true;
        }
        if (!meshOk) position = rawXfOk ? rawXf.Translation : FActor.Translation;
        bool posInvalid = ScatterPositionInvalid(position);
        if (posInvalid && Objaddr && !triedReplicated) {
            FVector replicated;
            if (ReadReplicatedLocation(Objaddr, replicated)) {
                position = replicated;
                if (haveMeshZ) position.Z = meshZ;
                meshOk = true;
            }
        }
        PositionValid = meshOk || (std::isfinite(position.X) && std::isfinite(position.Y) && std::isfinite(position.Z) &&
            fabsf(position.X) < 1.0e6f && fabsf(position.Y) < 1.0e6f &&
            (position.X != 0.f || position.Y != 0.f || position.Z != 0.f));
        if (PositionValid) FActor.Translation = position;
    }
    PositionValid = PositionValid && std::isfinite(FActor.Translation.X) &&
        std::isfinite(FActor.Translation.Y) && std::isfinite(FActor.Translation.Z) &&
        (FActor.Translation.X != 0 || FActor.Translation.Y != 0 || FActor.Translation.Z != 0);
    if (PositionValid) RelativeLocation = FActor.Translation;

    if (!bIsAI) {
        // Assignment only on a complete finite read; scatterRead zeroes the
        // destination on failure, which would otherwise flip the yaw to 0.
        float yawTmp = 0.f;
        DWORD yawRead = 0;
        mem::scatterRead(Handle, RootComponent + Off.RelativeRotation + 0x4, sizeof(float), (PBYTE)&yawTmp, &yawRead);
        if (yawRead == sizeof(float) && std::isfinite(yawTmp)) RotationYaw = yawTmp;
        else if (!std::isfinite(RotationYaw)) RotationYaw = 0.f;
    }
    if (useHealthBlock) {
        if (loadHealth()) {
            float hp = 0.f;
            if (ExtractScatterBlockField(healthBuf, healthLayout.size, healthLayout.base,
                                         Off.Health, &hp, sizeof(hp))) {
                CurHealth = hp;
            }
        }
    } else {
        mem::scatterRead(Handle, GPAttributeSetHealth + Off.Health, sizeof(FLOAT), (PBYTE)&CurHealth, &bytesRead);
    }

    if (!BisMyTeam)
    {
        mem::scatterRead(Handle, CharacterMovement + Off.Velocity, sizeof(FVector), (PBYTE)&Velocity, &bytesRead);
        if (useHealthBlock) {
            if (loadHealth()) {
                float dh = 0.f, alive = 0.f;
                if (ExtractScatterBlockField(healthBuf, healthLayout.size, healthLayout.base,
                                             Off.ImpendingDeathHealth, &dh, sizeof(dh))) DeathHealth = dh;
                if (ExtractScatterBlockField(healthBuf, healthLayout.size, healthLayout.base,
                                             Off.IsAlive, &alive, sizeof(alive))) IsAlive = alive;
            }
        } else {
            mem::scatterRead(Handle, GPAttributeSetHealth + Off.ImpendingDeathHealth, sizeof(FLOAT), (PBYTE)&DeathHealth, &bytesRead);
            mem::scatterRead(Handle, GPAttributeSetHealth + Off.IsAlive, sizeof(FLOAT), (PBYTE)&IsAlive, &bytesRead);
        }

        if (useSkelBlock) {
            if (loadSkel()) {
                uint64_t ba = 0, bb = 0;
                const bool okA = ExtractScatterBlockField(skelBuf, skelLayout.size, skelLayout.base,
                                                          Off.BoneArray, &ba, sizeof(ba));
                const bool okB = ExtractScatterBlockField(skelBuf, skelLayout.size, skelLayout.base,
                                                          Off.BoneArray + 0x10, &bb, sizeof(bb));
                if (okA || okB) BoneArray = ba != 0 ? ba : bb;
                float lr = 0.f, ls = 0.f;
                if (ExtractScatterBlockField(skelBuf, skelLayout.size, skelLayout.base,
                                             Off.LastRenderTimeOnScreen, &lr, sizeof(lr))) LastRenderTimeOnScreen = lr;
                if (ExtractScatterBlockField(skelBuf, skelLayout.size, skelLayout.base,
                                             Off.LastSubmitTime, &ls, sizeof(ls))) LastSubmitTime = ls;
            }
        } else {
            mem::scatterRead(Handle, USkeletalMeshComponent + Off.BoneArray, sizeof(uintptr_t), (PBYTE)&BoneArray, &bytesRead);
            mem::scatterRead(Handle, USkeletalMeshComponent + Off.BoneArray + 0x10, sizeof(uintptr_t), (PBYTE)&BoneArrayB, &bytesRead);
            mem::scatterRead(Handle, USkeletalMeshComponent + Off.LastRenderTimeOnScreen, sizeof(float), (PBYTE)&LastRenderTimeOnScreen, &bytesRead);
            mem::scatterRead(Handle, USkeletalMeshComponent + Off.LastSubmitTime, sizeof(float), (PBYTE)&LastSubmitTime, &bytesRead);
            BoneArray = BoneArray != 0 ? BoneArray : BoneArrayB;
        }
        if (!bIsAI)
        {
            mem::scatterRead(Handle, BlackBoard + Off.CurrentWeapon, sizeof(uintptr_t), (PBYTE)&CurrentWeapon, &bytesRead);
            CurrentWeapon = ResolveWeaponPointer(CurrentWeapon);
        }
        BoneArray &= 0xFFFFFFFFFFULL;
        // [骨骼指针持久缓存] BoneArray/USkeletalMeshComponent 每帧 scatter 重读，偶发读到0(对象重建/LOD)
        // 会让该角色这帧"无骨骼"→骨骼在"有/无"间跳变=闪烁。用 Objaddr 持久化上次有效指针兜底。
        {
            static std::unordered_map<uint64_t, uintptr_t> g_goodBoneArray;
            static std::unordered_map<uint64_t, uintptr_t> g_goodMesh;
            if (Objaddr) {
                if (BoneArray) g_goodBoneArray[Objaddr] = BoneArray;
                else { auto it=g_goodBoneArray.find(Objaddr); if(it!=g_goodBoneArray.end()) BoneArray=it->second; }
                if (USkeletalMeshComponent) g_goodMesh[Objaddr] = USkeletalMeshComponent;
                else { auto it=g_goodMesh.find(Objaddr); if(it!=g_goodMesh.end()) USkeletalMeshComponent=it->second; }
            }
        }
    }
    // [血量抗闪] 合法则写入持久缓存；非法(非有限/负/0但未死)则回退上次有效值。
    // Must cover teammates too: big-map/OSD renders teammate health while the
    // position LOD skips them on some frames.
    {
        const bool hpBad = !std::isfinite(CurHealth) || CurHealth < 0.f || (CurHealth == 0.f && IsAlive != 2.f);
        std::lock_guard<std::mutex> lk(g_charCacheMutex);
        if (!hpBad) {
            if (g_healthCache.size() > kCharCacheMaxEntries) g_healthCache.clear();
            if (g_aliveCache.size() > kCharCacheMaxEntries) g_aliveCache.clear();
            if (g_deathCache.size() > kCharCacheMaxEntries) g_deathCache.clear();
            if (Objaddr) g_healthCache[Objaddr] = CurHealth;
            if (Objaddr) g_aliveCache[Objaddr] = IsAlive;
            if (Objaddr && std::isfinite(DeathHealth)) g_deathCache[Objaddr] = DeathHealth;
        } else {
            auto hit = g_healthCache.find(Objaddr);
            if (hit != g_healthCache.end()) CurHealth = hit->second;
            else if (std::isfinite(MaxHealth) && MaxHealth > 0.01f) CurHealth = MaxHealth;
        }
    }
    //这里开始每个对象的二次分散设置
}

void Character::Bone_Read(VMMDLL_SCATTER_HANDLE Handle, FTransform* boneBlock,
                          std::uint8_t* weaponBlock, size_t weaponBlockBytes)
{
    // 骨骼读取把整块 64 根骨骼作为一个 scatter item，并校验世界坐标合理性；
    // 异常骨点回退该对象上一帧有效位置，抑制对象重建或坏读造成的骨骼闪烁。
    DWORD bytesRead = 0;

    if (!bIsAI && !BisMyTeam)
    {
        uint64_t weaponBase = 0;
        size_t weaponSize = 0;
        bool weaponExtracted = false;
        if (weaponBlock && WeaponFieldBlockLayout(weaponBase, weaponSize) &&
            weaponBlockBytes >= weaponSize && mem::IsValidPointer(CurrentWeapon)) {
            DWORD weaponRead = 0;
            mem::scatterRead(Handle, CurrentWeapon + weaponBase,
                             static_cast<DWORD>(weaponSize), weaponBlock, &weaponRead);
            if (weaponRead == weaponSize) {
                const auto field = [&](uint64_t offset, void* dst, size_t n) {
                    if (offset < weaponBase || offset - weaponBase > weaponSize ||
                        n > weaponSize - (offset - weaponBase)) return false;
                    std::memcpy(dst, weaponBlock + (offset - weaponBase), n);
                    return true;
                };
                weaponExtracted =
                    field(Off.WeaponID, &WeaponID, sizeof(WeaponID)) &&
                    field(Off.WeaponPartNodes, &WeaponPartNodes, sizeof(WeaponPartNodes)) &&
                    field(Off.CurrentModularWeaponDesc, &CurrentWeaponDesc, sizeof(CurrentWeaponDesc));
            }
        }
        if (!weaponExtracted && mem::IsValidPointer(CurrentWeapon)) {
            uint64_t value = 0;
            if (mem::Read(CurrentWeapon + Off.WeaponID, &value, sizeof(value))) WeaponID = value;
            value = 0;
            if (mem::Read(CurrentWeapon + Off.WeaponPartNodes, &value, sizeof(value))) WeaponPartNodes = value;
            value = 0;
            if (mem::Read(CurrentWeapon + Off.CurrentModularWeaponDesc, &value, sizeof(value))) CurrentWeaponDesc = value;
        }
        WeaponPartNodes &= 0xFFFFFFFFFFULL;
        CurrentWeaponDesc &= 0xFFFFFFFFFFULL;
        if (WeaponPartNodes) {
            uint64_t nodeWeaponId = mem::ReadEx<uint64_t>(WeaponPartNodes);
            if (nodeWeaponId) WeaponID = nodeWeaponId;
        }
        if (!WeaponID && CurrentWeaponDesc)
            WeaponID = mem::ReadEx<uint64_t>(CurrentWeaponDesc + Off.ModularWeaponDescPoorItemId);
    }

    // [骨骼抗闪] 骨骼基准四元数帧间 Slerp 低通。C2W 四元数逐帧抖动(实测~55%帧>2°)会让整副骨骼旋转晃动=闪。
    // 关键：Character 对象每帧被 GetData 重建，成员 SmoothQuat 每帧重置→平滑无效。故用 keyed-by-Objaddr 的持久 map 存平滑状态。
    static std::unordered_map<uint64_t, FQuat> g_smoothQuat;
    FMatrix Actor;
    {
        FQuat qRaw = FActor.Rotation;
        auto sit = g_smoothQuat.find(Objaddr);
        float sx,sy,sz,sw;
        if (sit != g_smoothQuat.end()) {
            FQuat prev = sit->second;
            float dot = prev.X*qRaw.X + prev.Y*qRaw.Y + prev.Z*qRaw.Z + prev.W*qRaw.W;
            float qx=qRaw.X, qy=qRaw.Y, qz=qRaw.Z, qw=qRaw.W;
            if (dot < 0.f) { qx=-qx; qy=-qy; qz=-qz; qw=-qw; dot=-dot; }
            float t = 0.35f;
            if (dot < 0.995f) t = 0.15f;
            sx=prev.X+(qx-prev.X)*t; sy=prev.Y+(qy-prev.Y)*t; sz=prev.Z+(qz-prev.Z)*t; sw=prev.W+(qw-prev.W)*t;
        } else { sx=qRaw.X; sy=qRaw.Y; sz=qRaw.Z; sw=qRaw.W; }
        float len=sqrtf(sx*sx+sy*sy+sz*sz+sw*sw); if(len<1e-6f)len=1.f;
        sx/=len; sy/=len; sz/=len; sw/=len;
        if (Objaddr) g_smoothQuat[Objaddr] = FQuat(sx,sy,sz,sw);
        FQuat qs(sx,sy,sz,sw);
        FTransform baseT(qs, FActor.Translation, FActor.Scale3D);
        Actor = baseT.ToMatrixWithScale();
    }

    if (!BisMyTeam)
    {
            // [骨骼读取校验] 整块读取 64 根骨骼（1 个 scatter item），取用其中 19 根；
            // 读失败/非有限值/塌到世界原点 → 回退该骨点上一帧有效值，杜绝垃圾骨骼=闪。
            static std::unordered_map<uint64_t, std::array<FVector,19>> g_boneHist;
            static std::unordered_map<uint64_t, std::array<bool,19>>    g_boneHistOk;
            std::array<FVector,19> _cur; std::array<bool,19> _curOk{};
            auto _hit = g_boneHist.find(Objaddr);
            bool haveBoneBlock = false;
            if (boneBlock) {
                DWORD blockBytes = 0;
                mem::scatterRead(Handle, BoneArray,
                                 static_cast<DWORD>(sizeof(FTransform) * 64),
                                 reinterpret_cast<PBYTE>(boneBlock), &blockBytes);
                haveBoneBlock = blockBytes == sizeof(FTransform) * 64;
            }
            for (size_t i = 0; i < BoneID.size() && i < 19; i++)
            {
                FTransform bone{};
                bool _boneRead = false;
                if (haveBoneBlock && BoneID[i] >= 0 && BoneID[i] < 64) {
                    bone = boneBlock[BoneID[i]];
                    _boneRead = true;
                } else if (!boneBlock) {
                    DWORD _br = 0;
                    mem::scatterRead(Handle, BoneArray + BoneID[i] * 0x30, sizeof(FTransform), (PBYTE)&bone, &_br);
                    _boneRead = _br == sizeof(FTransform);
                }
                bool ok = _boneRead
                    && std::isfinite(bone.Translation.X) && std::isfinite(bone.Translation.Y) && std::isfinite(bone.Translation.Z)
                    && std::isfinite(bone.Rotation.X) && std::isfinite(bone.Rotation.Y) && std::isfinite(bone.Rotation.Z) && std::isfinite(bone.Rotation.W);
                FVector wp{0,0,0};
                if (ok) {
                    FMatrix boneMatrix = bone.ToMatrixWithScale();
                    wp = bone.MarixToVector(boneMatrix.MatrixMulti(Actor));
                    float dActor = sqrtf((wp.X-FActor.Translation.X)*(wp.X-FActor.Translation.X)+(wp.Y-FActor.Translation.Y)*(wp.Y-FActor.Translation.Y)+(wp.Z-FActor.Translation.Z)*(wp.Z-FActor.Translation.Z));
                    bool nearOrigin = (fabsf(wp.X)<1.f && fabsf(wp.Y)<1.f && fabsf(wp.Z)<1.f);
                    if (nearOrigin && dActor > 100.f) ok = false;
                    if (ok && dActor > 5000.f) ok = false;
                }
                if (ok) { BonePos[i]=wp; _cur[i]=wp; _curOk[i]=true; }
                else if (Objaddr && _hit!=g_boneHist.end() && g_boneHistOk[Objaddr][i]) {
                    BonePos[i]=_hit->second[i]; _cur[i]=_hit->second[i]; _curOk[i]=true;
                } else { BonePos[i]=FVector{FActor.Translation.X,FActor.Translation.Y,FActor.Translation.Z}; _cur[i]=BonePos[i]; }
            }
            if (Objaddr) { g_boneHist[Objaddr]=_cur; g_boneHistOk[Objaddr]=_curOk; }
    }
}











