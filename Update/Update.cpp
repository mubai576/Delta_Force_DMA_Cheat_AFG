#include <unordered_map>
#include "Update.h"
#include "../Function/Function.h"
#include "../Function/Logger.h"
#include "../Read/Positions.h"
#include "../Read/PositionReader.hpp"
#include "../Game/Offsets.h"
#include "../Memory/AtkChain.h"
#include "ArmorArrayLayout.h"
#include "BoneBatch.h"
#include <memory>
#include "PickupBatch.h"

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
    using GamePositions::PointerCheck;
    return GamePositions::ResolveProtectedPointer(raw, [owner](uint64_t c) {
        if (!mem::IsValidPointer(c) || (c & 7)) return PointerCheck::Invalid;
        uint64_t outer = 0;
        if (!mem::Read(c + 0x10, &outer, sizeof(outer))) {
            return PointerCheck::ReadFailed;
        }
        return (outer & 0xFFFFFFFFFFULL) == (owner & 0xFFFFFFFFFFULL)
                   ? PointerCheck::Valid
                   : PointerCheck::Invalid;
    });
}

static uint64_t ResolveHealthSetPointer(uint64_t raw) {
    using GamePositions::PointerCheck;
    return GamePositions::ResolveProtectedPointer(raw, [](uint64_t c) {
        if (!mem::IsValidPointer(c) || (c & 7)) return PointerCheck::Invalid;
        float h = 0.f, mh = 0.f;
        if (!mem::Read(c + Off.Health, &h, sizeof(h)) ||
            !mem::Read(c + Off.MaxHealth, &mh, sizeof(mh))) {
            return PointerCheck::ReadFailed;
        }
        return std::isfinite(h) && std::isfinite(mh) && h >= 0.f &&
                       h <= 100000.f && mh > 0.f && mh <= 100000.f
                   ? PointerCheck::Valid
                   : PointerCheck::Invalid;
    });
}

static uint64_t ResolveWeaponPointer(uint64_t raw) {
    using GamePositions::PointerCheck;
    return GamePositions::ResolveProtectedPointer(raw, [](uint64_t c) {
        if (!mem::IsValidPointer(c) || (c & 7)) return PointerCheck::Invalid;
        uint64_t nodes = 0; uint32_t count = 0;
        if (!mem::Read(c + Off.WeaponPartNodes, &nodes, sizeof(nodes)) ||
            !mem::Read(c + Off.WeaponPartNodes + 8, &count, sizeof(count))) {
            return PointerCheck::ReadFailed;
        }
        if (count > 256u) return PointerCheck::Invalid;
        if (count == 0) return PointerCheck::Valid;
        if (!mem::IsValidPointer(nodes) || (nodes & 7)) {
            return PointerCheck::Invalid;
        }
        uint64_t id = 0;
        if (!mem::Read(nodes, &id, sizeof(id))) {
            return PointerCheck::ReadFailed;
        }
        return id >= 10000000000ULL && id <= 99999999999ULL
                   ? PointerCheck::Valid
                   : PointerCheck::Invalid;
    });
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

namespace {
std::mutex g_game_scene_mutex;
scene_classifier::SceneClassifier g_game_scene_classifier;
scene_classifier::SceneSnapshot g_game_scene_snapshot;
std::atomic<bool> g_game_scene_key_allowed{ false };

void ApplyStableGameScene(const scene_classifier::SceneSnapshot& snapshot) {
    const int scene = [&]() {
        switch (snapshot.scene) {
            case scene_classifier::Scene::Lobby: return 1;
            case scene_classifier::Scene::SafeHouse: return 1;
            case scene_classifier::Scene::Range: return 2;
            case scene_classifier::Scene::Match:
            case scene_classifier::Scene::UnsupportedBattle:
                return 3;
            default:
                return 0;
        }
    }();
    开关.场景 = scene;
    开关.是否对局 =
        snapshot.scene == scene_classifier::Scene::Match ||
        snapshot.scene == scene_classifier::Scene::UnsupportedBattle;
    开关.靶场 = snapshot.isTrainingRange;
    开关.大战场 = snapshot.isLargeBattlefield;
    开关.当前地图 = snapshot.mapName;
}

scene_classifier::SceneSnapshot ObserveGameScene(
    const scene_classifier::SceneObservation& observation) {
    scene_classifier::SceneSnapshot snapshot;
    bool changed = false;
    {
        std::lock_guard<std::mutex> lock(g_game_scene_mutex);
        const scene_classifier::SceneSnapshot previous = g_game_scene_snapshot;
        snapshot = g_game_scene_classifier.Observe(observation);
        g_game_scene_snapshot = snapshot;
        changed = previous.scene != snapshot.scene ||
                  previous.world != snapshot.world ||
                  previous.mapId != snapshot.mapId ||
                  previous.mapName != snapshot.mapName;
        ApplyStableGameScene(snapshot);
    }

    const bool allowKey =
        scene_classifier::PositionKeyAcquisitionAllowed(snapshot, observation);
    if (g_game_scene_key_allowed.exchange(
            allowKey, std::memory_order_acq_rel) != allowKey) {
        GamePositions::SetKeyAcquisitionAllowed(allowKey);
    }

    if (changed) {
        LOG_INFO("场景", "稳定场景已确认：场景=%d 靶场=%d 大战场=%d 地图=%s 世界=0x%llX。",
                 static_cast<int>(snapshot.scene),
                 snapshot.isTrainingRange ? 1 : 0,
                 snapshot.isLargeBattlefield ? 1 : 0,
                 snapshot.mapName.c_str(),
                 static_cast<unsigned long long>(snapshot.world));
    }
    return snapshot;
}
}  // namespace

scene_classifier::SceneSnapshot CurrentStableGameScene() {
    std::lock_guard<std::mutex> lock(g_game_scene_mutex);
    return g_game_scene_snapshot;
}

bool GameSceneAllowsPositionKeyAcquisition() {
    return g_game_scene_key_allowed.load(std::memory_order_acquire);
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
    scene_classifier::SceneObservation sceneObservation;
    {
        uint64_t observedWorld = 0;
        const bool worldReadOk =
            mem::Read(Base + Off.Uworld, &observedWorld, sizeof(observedWorld)) &&
            scene_classifier::IsPlausibleWorldAddress(observedWorld);
        if (worldReadOk) {
            Uworld = observedWorld;
            GamePositions::SetWorld(Uworld);
        } else {
            const auto stable = CurrentStableGameScene();
            Uworld = scene_classifier::IsPlausibleWorldAddress(s_cacheWorld)
                         ? s_cacheWorld
                         : stable.world;
        }
        sceneObservation.worldReadOk = worldReadOk;
        sceneObservation.world = worldReadOk ? observedWorld : Uworld;
    }
    if (!mem::IsValidPointer(Uworld)) return;

    bool gameStateResolved = false;
    if (current) {
        // [离散读] UWorld 一级字段一次批读：NetDriver / GameState / GameInstance / ULevels
        uint64_t _net = 0, _gs = 0, _gi = 0; uintptr_t _lv = 0; int _lvc = 0;
        mem::ReadSpec _s[5] = {
            {Uworld + Off.NetDriver, &_net, sizeof(_net)},
            {Uworld + Off.GameState, &_gs, sizeof(_gs)},
            {Uworld + Off.GameInstance, &_gi, sizeof(_gi)},
            {Uworld + Off.ULevelArray, &_lv, sizeof(_lv)},
            {Uworld + Off.ULevelArray_Count, &_lvc, sizeof(_lvc)},
        };
        bool _sOk[5] = {};
        mem::ReadBatchChecked(_s, 5, _sOk);   // 5 读 -> 1 IOCTL
        NetDriver = _net & 0xFFFFFFFFFFULL;
        {
            const auto resolve_gs = [](std::uint64_t raw,
                                       bool* resolvedOut) -> std::uint64_t {
                using GamePositions::PointerCheck;
                if (resolvedOut) *resolvedOut = false;
                const auto low = raw & 0xFFFFFFFFFFULL;
                const auto valid = [](std::uint64_t c) -> PointerCheck {
                    if (!mem::IsValidPointer(c) || (c & 7)) {
                        return PointerCheck::Invalid;
                    }
                    std::uint64_t arr = 0; std::uint32_t cnt = 0;
                    mem::ReadSpec specs[2] = {
                        {c + 0x388, &arr, sizeof(arr)},
                        {c + 0x390, &cnt, sizeof(cnt)},
                    };
                    bool ok[2] = {};
                    mem::ReadBatchChecked(specs, 2, ok);
                    if (!ok[0] || !ok[1]) {
                        return PointerCheck::ReadFailed;
                    }
                    if (cnt > 4096u) return PointerCheck::Invalid;
                    if (cnt && (!mem::IsValidPointer(arr) || (arr & 7))) {
                        return PointerCheck::Invalid;
                    }
                    return PointerCheck::Valid;
                };
                if (!low) return 0;
                const PointerCheck lowState = valid(low);
                if (lowState == PointerCheck::Valid) {
                    if (resolvedOut) *resolvedOut = true;
                    return low;
                }
                if (lowState == PointerCheck::ReadFailed) {
                    return 0;
                }
                auto key = GamePositions::ProtectedPointerKey();
                auto decoded = (low ^ key) & 0xFFFFFFFFFFULL;
                if (decoded != low) {
                    const PointerCheck decodedState = valid(decoded);
                    if (decodedState == PointerCheck::Valid) {
                        if (resolvedOut) *resolvedOut = true;
                        return decoded;
                    }
                    if (decodedState == PointerCheck::ReadFailed) {
                        return 0;
                    }
                }
                GamePositions::InvalidateProtectedPointerKey();
                const auto key2 = GamePositions::ProtectedPointerKey();
                if (key2 != key) {
                    decoded = (low ^ key2) & 0xFFFFFFFFFFULL;
                    if (decoded != low) {
                        const PointerCheck decodedState = valid(decoded);
                        if (decodedState == PointerCheck::Valid) {
                            if (resolvedOut) *resolvedOut = true;
                            return decoded;
                        }
                    }
                }
                return 0;
            };
            ADFMGameState = _sOk[1] ? resolve_gs(_gs, &gameStateResolved) : 0;
        }
        {
            using GamePositions::PointerCheck;
            const auto gi_valid = [](std::uint64_t c) -> PointerCheck {
                if (!mem::IsValidPointer(c) || (c & 7)) {
                    return PointerCheck::Invalid;
                }
                uint64_t lp = 0; uint32_t cnt = 0;
                mem::ReadSpec specs[2] = {
                    {c + Off.LocalPlayers, &lp, sizeof(lp)},
                    {c + Off.LocalPlayers + 8, &cnt, sizeof(cnt)},
                };
                bool ok[2] = {};
                mem::ReadBatchChecked(specs, 2, ok);
                if (!ok[0] || !ok[1]) return PointerCheck::ReadFailed;
                return mem::IsValidPointer(lp) && (lp & 7) == 0 &&
                               cnt > 0 && cnt <= 16
                           ? PointerCheck::Valid
                           : PointerCheck::Invalid;
            };
            if (_sOk[2]) {
                auto gi = GamePositions::ResolveProtectedPointer(_gi, gi_valid);
                if (!gi) gi = _gi & 0xFFFFFFFFFFULL;
                _prefetchGameInstance = gi;
            }
        }
        ULevels = _lv; ULevelsCount = _lvc;
    } else {
        NetDriver = mem::ReadEx<uintptr_t>(Uworld + Off.NetDriver) & 0xFFFFFFFFFFULL;
        ADFMGameState = mem::ReadEx<uintptr_t>(Uworld + Off.GameState) & 0xFFFFFFFFFFULL;
        gameStateResolved = mem::IsValidPointer(ADFMGameState);
        if (!开关.台服 && !current) {
            int gsNameIndex = 0;
            const bool gsNameReadOk = gameStateResolved &&
                mem::Read(ADFMGameState + Off.FName, &gsNameIndex, sizeof(gsNameIndex));
            if (!gsNameReadOk || gsNameIndex == 0) {
                ADFMGameState = GetNewPrt(Base, Uworld + Off.GameState);
                gameStateResolved = mem::IsValidPointer(ADFMGameState);
            }
        }
    }
    if (Uworld != s_cacheWorld) {
        // Actor addresses are recycled across matches; never reuse last match's
        // health/alive/death values for a new world.
        s_cacheWorld = Uworld;
        ClearCharacterCaches();
    }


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
    uint64_t localPlayerRaw = 0;
    bool localPlayerReadOk = false;
    if (current && mem::IsValidPointer(GameInstance)) {
        uint64_t localPlayersRaw = 0;
        const bool localPlayersReadOk =
            mem::Read(GameInstance + Off.LocalPlayers, &localPlayersRaw,
                      sizeof(localPlayersRaw));
        const uint64_t localPlayersLow =
            localPlayersRaw & 0xFFFFFFFFFFULL;
        if (localPlayersReadOk &&
            mem::IsValidPointer(localPlayersLow) &&
            (localPlayersLow & 7) == 0) {
            LocalPlayers = localPlayersLow;
        } else if (localPlayersReadOk && localPlayersLow != 0) {
            LocalPlayers = GamePositions::ResolveProtectedPointer(
                localPlayersRaw,
                [](std::uint64_t c) { return mem::IsValidPointer(c) && (c & 7) == 0; });
        }
        uint64_t ps_array = 0; uint32_t ps_count = 0;
        if (gameStateResolved && mem::IsValidPointer(ADFMGameState)) {
            mem::ReadSpec specs[2] = {
                {ADFMGameState + 0x388, &ps_array, sizeof(ps_array)},
                {ADFMGameState + 0x390, &ps_count, sizeof(ps_count)},
            };
            bool ok[2] = {};
            if (!mem::ReadBatchChecked(specs, 2, ok) || !ok[0] || !ok[1]) {
                ps_array = 0;
                ps_count = 0;
            }
        }
        auto in_player_array = [&](uint64_t ps, bool* readFailed) -> bool {
            if (readFailed) *readFailed = false;
            if (!mem::IsValidPointer(ps) || (ps & 7)) return false;
            if (mem::IsValidPointer(ps_array) && ps_count > 0 && ps_count <= 4096) {
                const uint32_t scan = ps_count < 64 ? ps_count : 64;
                for (uint32_t i = 0; i < scan; ++i) {
                    uint64_t e = 0;
                    if (!mem::Read(ps_array + static_cast<uint64_t>(i) * 8ULL,
                                   &e, sizeof(e))) {
                        if (readFailed) *readFailed = true;
                        return false;
                    }
                    if ((e & 0xFFFFFFFFFFULL) == ps) return true;
                }
                return false;
            }
            uint32_t name_id = 0;
            if (!mem::Read(ps + 0x1C, &name_id, sizeof(name_id))) {
                if (readFailed) *readFailed = true;
                return false;
            }
            return true;
        };
        if (mem::IsValidPointer(LocalPlayers)) {
            localPlayerReadOk =
                mem::Read(LocalPlayers + Off.UPlayer, &localPlayerRaw,
                          sizeof(localPlayerRaw));
            const uint64_t up_low = localPlayerRaw & 0xFFFFFFFFFFULL;
            const auto accept_pawn = [&](uint64_t pc, uint64_t pawn,
                                         bool* readFailed) -> bool {
                if (readFailed) *readFailed = false;
                if (!mem::IsValidPointer(pc) || (pc & 7) ||
                    !mem::IsValidPointer(pawn) || (pawn & 7)) {
                    return false;
                }
                uint64_t back = 0;
                if (!mem::Read(pawn + 0x390, &back, sizeof(back))) {
                    if (readFailed) *readFailed = true;
                    return false;
                }
                bool arrayReadFailed = false;
                if (!in_player_array(back & 0xFFFFFFFFFFULL,
                                     &arrayReadFailed)) {
                    if (readFailed) *readFailed = arrayReadFailed;
                    return false;
                }
                resolvedPC = pc;
                resolvedPawn = pawn;
                return true;
            };
            bool plaintextReadFailed = false;
            const auto try_plaintext_chain = [&]() -> bool {
                plaintextReadFailed = false;
                if (!mem::IsValidPointer(up_low) || (up_low & 7)) return false;
                uint64_t pc_raw = 0;
                if (!mem::Read(up_low + Off.PlayerController, &pc_raw,
                               sizeof(pc_raw))) {
                    plaintextReadFailed = true;
                    return false;
                }
                const uint64_t pc_low = pc_raw & 0xFFFFFFFFFFULL;
                if (!mem::IsValidPointer(pc_low) || (pc_low & 7)) return false;
                uint64_t pawn_raw = 0;
                if (!mem::Read(pc_low + Off.APawn, &pawn_raw,
                               sizeof(pawn_raw))) {
                    plaintextReadFailed = true;
                    return false;
                }
                const uint64_t pawn_low = pawn_raw & 0xFFFFFFFFFFULL;
                return accept_pawn(pc_low, pawn_low, &plaintextReadFailed);
            };
            if (localPlayerReadOk && localPlayerRaw != 0 &&
                !try_plaintext_chain() && !plaintextReadFailed) {
                // 受保护指针只在明文链“读取成功但结构不匹配”时取一次
                // 密钥；瞬时读失败不能触发密钥探测，避免大厅/靶场因为
                // 偶发传输错误反复进入重量级解密链路。
                const auto key = GamePositions::ProtectedPointerKey();
                const uint64_t up_decoded =
                    ((up_low ^ key) & 0xFFFFFFFFFFULL);
                const uint64_t up_cands[2] = {up_low, up_decoded};
                const size_t up_count = up_decoded != up_low ? 2u : 1u;
                for (size_t ui = 0; ui < up_count; ++ui) {
                    const uint64_t up = up_cands[ui];
                    if (!mem::IsValidPointer(up) || (up & 7)) continue;
                    uint64_t pc_raw = 0;
                    if (!mem::Read(up + Off.PlayerController, &pc_raw,
                                   sizeof(pc_raw))) {
                        continue;
                    }
                    const uint64_t pc_low = pc_raw & 0xFFFFFFFFFFULL;
                    const uint64_t pc_decoded =
                        ((pc_low ^ key) & 0xFFFFFFFFFFULL);
                    const uint64_t pc_cands[2] = {pc_low, pc_decoded};
                    const size_t pc_count =
                        pc_decoded != pc_low ? 2u : 1u;
                    for (size_t pi = 0; pi < pc_count; ++pi) {
                        const uint64_t pc = pc_cands[pi];
                        if (!mem::IsValidPointer(pc) || (pc & 7)) continue;
                        uint64_t pawn_raw = 0;
                        if (!mem::Read(pc + Off.APawn, &pawn_raw,
                                       sizeof(pawn_raw))) {
                            continue;
                        }
                        const uint64_t pawn_low =
                            pawn_raw & 0xFFFFFFFFFFULL;
                        const uint64_t pawn_decoded =
                            ((pawn_low ^ key) & 0xFFFFFFFFFFULL);
                        const uint64_t pawn_cands[2] = {
                            pawn_low, pawn_decoded};
                        const size_t pawn_count =
                            pawn_decoded != pawn_low ? 2u : 1u;
                        for (size_t wi = 0; wi < pawn_count; ++wi) {
                            if (accept_pawn(pc, pawn_cands[wi], nullptr)) break;
                        }
                        if (resolvedPawn) break;
                    }
                    if (resolvedPawn) break;
                }
            }
        }
        if (resolvedPC) {
            GData::PlayerController = resolvedPC;
            GData::APawn = resolvedPawn;
        } else {
            UPlayer = (localPlayerReadOk ? localPlayerRaw : 0) &
                      0xFFFFFFFFFFULL;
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
    if (!current && !开关.台服 && GData::APawn != 0 &&
        mem::ReadEx<int>(GData::APawn + Off.FName) == 0)
    {
        GData::APawn = GetNewPrt(Base, GData::PlayerController + Off.APawn);
    }

    // [SCENE] World/GameState/Map/Pawn 组成一轮完整观测，由纯状态机连续确认后
    // 再发布；任意字段瞬时失败都保留上一稳定场景，避免模型随单次读失败抖动。
    std::string gameStateClassName = "None";
    std::string pawnClassName = "None";
    scene_classifier::SceneSnapshot stableScene;
    {
        mem::ReadSpec specs[4] = {};
        bool specsOk[4] = {};
        size_t specCount = 0;
        int gameStateNameSpec = -1;
        int pawnNameSpec = -1;
        int rawMapSpec = -1;
        int mirrorMapSpec = -1;
        int gameStateNameIndex = 0;
        int pawnNameIndex = 0;
        uint32_t rawMapId = 0;
        uint32_t mirrorMapId = 0;

        const uint64_t gameStateAddress =
            gameStateResolved ? ADFMGameState : 0;
        const uint64_t pawnAddress =
            GData::APawn.load(std::memory_order_acquire);
        if (mem::IsValidPointer(gameStateAddress)) {
            gameStateNameSpec = static_cast<int>(specCount);
            specs[specCount++] = {
                gameStateAddress + Off.FName,
                &gameStateNameIndex, sizeof(gameStateNameIndex)};
            if (current) {
                rawMapSpec = static_cast<int>(specCount);
                specs[specCount++] = {
                    gameStateAddress + 0x5E0,
                    &rawMapId, sizeof(rawMapId)};
                mirrorMapSpec = static_cast<int>(specCount);
                specs[specCount++] = {
                    gameStateAddress + 0x720,
                    &mirrorMapId, sizeof(mirrorMapId)};
            } else {
                rawMapSpec = static_cast<int>(specCount);
                specs[specCount++] = {
                    gameStateAddress + Off.MapConfig + 0x10,
                    &rawMapId, sizeof(rawMapId)};
            }
        }
        if (mem::IsValidPointer(pawnAddress)) {
            pawnNameSpec = static_cast<int>(specCount);
            specs[specCount++] = {
                pawnAddress + Off.FName,
                &pawnNameIndex, sizeof(pawnNameIndex)};
        }

        if (specCount > 0u) {
            mem::ReadBatchChecked(specs, specCount, specsOk);
        }

        const bool gameStateNameIndexOk =
            gameStateNameSpec >= 0 && specsOk[gameStateNameSpec];
        const bool pawnNameIndexOk =
            pawnNameSpec >= 0 && specsOk[pawnNameSpec];
        if (gameStateNameIndexOk) {
            gameStateClassName = GetFname(gameStateNameIndex);
        }
        if (pawnNameIndexOk) {
            pawnClassName = GetFname(pawnNameIndex);
        }

        const bool gameStateNameReadOk =
            gameStateNameIndexOk && !gameStateClassName.empty() &&
            gameStateClassName != "None";
        const bool pawnNameReadOk =
            pawnNameIndexOk && !pawnClassName.empty() &&
            pawnClassName != "None";
        const bool rawMapReadOk =
            rawMapSpec >= 0 && specsOk[rawMapSpec];
        const bool mirrorMapReadOk =
            mirrorMapSpec >= 0 && specsOk[mirrorMapSpec];

        sceneObservation.mapReadOk = rawMapReadOk || mirrorMapReadOk;
        sceneObservation.rawMapId = rawMapReadOk ? rawMapId : 0;
        sceneObservation.mirrorMapId =
            mirrorMapReadOk ? mirrorMapId : 0;
        sceneObservation.gameStateReadOk =
            gameStateResolved && gameStateNameReadOk;
        sceneObservation.isSafehouse =
            sceneObservation.gameStateReadOk &&
            gameStateClassName == "BP_GameState_IrisSafeHouse_C";
        sceneObservation.pawnReadOk = pawnNameReadOk;
        sceneObservation.pawnKind =
            scene_classifier::ClassifyPawnClassName(pawnClassName);

        stableScene = ObserveGameScene(sceneObservation);
        MapConfig = stableScene.mapId;

        static auto lastDbg = std::chrono::steady_clock::now();
        auto nowDbg = std::chrono::steady_clock::now();
        if (nowDbg - lastDbg >= std::chrono::seconds(3)) {
            LOG_DEBUG("场景",
                "场景观测：稳定=%d 地图=%s 世界读=%d 地图读=%d(%u/%u) "
                "GameState读=%d(%s) Pawn读=%d(%s/%d) 控制器=0x%llX APawn=0x%llX。",
                static_cast<int>(stableScene.scene),
                stableScene.mapName.c_str(),
                sceneObservation.worldReadOk ? 1 : 0,
                sceneObservation.mapReadOk ? 1 : 0,
                sceneObservation.rawMapId,
                sceneObservation.mirrorMapId,
                sceneObservation.gameStateReadOk ? 1 : 0,
                gameStateClassName.c_str(),
                sceneObservation.pawnReadOk ? 1 : 0,
                pawnClassName.c_str(),
                static_cast<int>(sceneObservation.pawnKind),
                static_cast<unsigned long long>(GData::PlayerController),
                static_cast<unsigned long long>(
                    GData::APawn.load(std::memory_order_relaxed)));
            lastDbg = nowDbg;
        }
    }

    if (!stableScene.isSafehouse)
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
    else if (stableScene.isSafehouse)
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
    bool 当前需要融合 = (!stableScene.isSafehouse);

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
    if (!mem::isCr3 && atk_chain::Available() &&
        mem::IsValidPointer(CurrentWeapon)) {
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
    // ATK 不可用或链式读取失败时的回退：按依赖层推进，每层把可并行的
    // 主弹道链与后坐力支链合并为一次批量直读，不再串行 ReadEx。
    FireRecoil = 0;
    if (!mem::IsValidPointer(CurrentWeapon)) return 0.0f;

    const auto readLayer = [](mem::ReadSpec* specs, int count, bool* ok) {
        if (!specs || !ok || count <= 0) return false;
        return mem::ReadBatchChecked(
            specs, static_cast<size_t>(count), ok);
    };

    const bool wantRecoil = Off.FireShakeComponent && Off.FireShakeRecoil;
    uint64_t firingRaw = 0;
    uint64_t fireShakeRaw = 0;
    mem::ReadSpec layer1[2] = {
        { CurrentWeapon + Off.UWeaponDataComponentFiring,
          &firingRaw, sizeof(firingRaw) },
    };
    bool layer1Ok[2] = { false, false };
    int layer1Count = 1;
    if (wantRecoil) {
        layer1[layer1Count++] = { CurrentWeapon + Off.FireShakeComponent,
                                  &fireShakeRaw, sizeof(fireShakeRaw) };
    }
    readLayer(layer1, layer1Count, layer1Ok);
    uint64_t firing = 0;
    const bool haveFiring = bone_batch::AcceptResolvedPointer(
        layer1Ok[0], firingRaw, &firing);
    uint64_t fireShake = 0;
    const bool haveFireShake = wantRecoil && bone_batch::AcceptResolvedPointer(
        layer1Ok[1], fireShakeRaw, &fireShake);

    // 后坐力组件链（新 SDK / 当前 build 实测）：
    // WeaponBase + 0xBD0 -> WeaponFuncComponentFireShake
    //     + 0x978 -> WeaponFireRecoilDFM
    // TargetRotation(Vector2D{X=Yaw,Y:Pitch}) ?? WeaponFireRecoilDFM + 0x1C40?
    // 由 Read.cpp 分散读取后换算为 FRotator Recoil（单发后坐力预告偏移，不是累计值）。
    uint64_t recoilBaseRaw = 0;
    uint64_t recoilObjRaw = 0;
    mem::ReadSpec layer2[2] = {};
    bool layer2Ok[2] = { false, false };
    int layer2Count = 0;
    const int recoilBaseIndex = haveFiring ? layer2Count++ : -1;
    if (haveFiring) {
        layer2[recoilBaseIndex] = {
            firing + Off.UGPWeaponFireRecoilBase,
            &recoilBaseRaw, sizeof(recoilBaseRaw)
        };
    }
    const int recoilObjIndex = haveFireShake ? layer2Count++ : -1;
    if (haveFireShake) {
        layer2[recoilObjIndex] = {
            fireShake + Off.FireShakeRecoil,
            &recoilObjRaw, sizeof(recoilObjRaw)
        };
    }
    if (layer2Count > 0) readLayer(layer2, layer2Count, layer2Ok);

    uint64_t recoilBase = 0;
    bool bulletAlive = recoilBaseIndex >= 0 &&
        bone_batch::AcceptResolvedPointer(
            layer2Ok[recoilBaseIndex], recoilBaseRaw, &recoilBase);
    uint64_t recoilObj = 0;
    if (recoilObjIndex >= 0 &&
        bone_batch::AcceptResolvedPointer(
            layer2Ok[recoilObjIndex], recoilObjRaw, &recoilObj)) {
        FireRecoil = recoilObj;
    }

    uint64_t funcRaw = 0;
    uint64_t fireModeBaseRaw = 0;
    uint64_t paramsRaw = 0;
    uint64_t func = 0;
    uint64_t fireModeBase = 0;
    uint64_t paramsBase = 0;
    if (bulletAlive) {
        mem::ReadSpec spec{ recoilBase + Off.UGPWeaponFuncComponentFiring,
                            &funcRaw, sizeof(funcRaw) };
        bool ok = false;
        readLayer(&spec, 1, &ok);
        bulletAlive = bone_batch::AcceptResolvedPointer(ok, funcRaw, &func);
    }
    if (bulletAlive) {
        mem::ReadSpec spec{ func + Off.UGPWeaponFireModeBase,
                            &fireModeBaseRaw, sizeof(fireModeBaseRaw) };
        bool ok = false;
        readLayer(&spec, 1, &ok);
        bulletAlive = bone_batch::AcceptResolvedPointer(
            ok, fireModeBaseRaw, &fireModeBase);
    }
    if (bulletAlive) {
        mem::ReadSpec spec{ fireModeBase + Off.UGPWeaponFireModeParamsBase,
                            &paramsRaw, sizeof(paramsRaw) };
        bool ok = false;
        readLayer(&spec, 1, &ok);
        bulletAlive = bone_batch::AcceptResolvedPointer(ok, paramsRaw, &paramsBase);
    }
    if (!bulletAlive) return 0.0f;

    float bulletSpeed = 0.0f;
    mem::ReadSpec finalSpec{ paramsBase + Off.BulletBaseParam,
                             &bulletSpeed, sizeof(bulletSpeed) };
    bool finalOk = false;
    readLayer(&finalSpec, 1, &finalOk);
    return finalOk ? bulletSpeed : 0.0f;
}

// WeaponID / WeaponPartNodes / CurrentModularWeaponDesc live within ~0x280
// bytes of each other. Reading one contiguous block is a single scatter item
// per player instead of three, which matters on ATK/QUIC where item count
// drives the number of driver batches.
static bool WeaponFieldBlockLayout(uint64_t& base, size_t& size) {
    const bone_batch::WeaponBlockLayout layout =
        bone_batch::ResolveWeaponBlockLayout(
            Off.WeaponID, Off.WeaponPartNodes, Off.CurrentModularWeaponDesc);
    if (!layout.valid) return false;
    base = layout.base;
    size = layout.size;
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
        // Read the whole cached bone table (65 * 0x30 = 0xC30 bytes) as one
        // scatter item per
        // character instead of 19 separate items. On ATK remote QUIC, the
        // driver scatter limit is 64 items per batch: 1 item/char keeps 20+
        // characters in a single round trip, while 19 items/char split every
        // 3 characters into another QUIC request.
        if (mem::IsValidPointer(BoneArray)) {
            mem::scatterPrep(
                Handle, BoneArray,
                static_cast<int>(sizeof(FTransform) * bone_batch::kBoneCount));
            prepared = true;
        }
    }
    return prepared;
}

namespace {

constexpr size_t kAtkBoneBlockBytes =
    sizeof(FTransform) * bone_batch::kBoneCount;
constexpr size_t kAtkWeaponBlockBytes = bone_batch::kWeaponBlockLimit;

enum class Wave1Kind : uint8_t {
    WeaponBlock,
    WeaponId,
    WeaponPartNodes,
    WeaponDesc,
    BoneBlock,
};

struct Wave1Ref {
    size_t slot = 0;
    Wave1Kind kind = Wave1Kind::BoneBlock;
};

struct Wave2Ref {
    size_t slot = 0;
    bool isDesc = false;
    uint64_t address = 0;
};

struct NarrowRef {
    size_t slot = 0;
    Wave1Kind kind = Wave1Kind::WeaponId;
};

struct AtkBoneSlot {
    size_t charIndex = 0;
    alignas(16) std::uint8_t boneBytes[kAtkBoneBlockBytes]{};
    alignas(8) std::uint8_t weaponBytes[kAtkWeaponBlockBytes]{};
    bool boneAttempted = false;
    bool boneLoaded = false;
    bool weaponBlockAttempted = false;
    bool weaponBlockCompleted = false;
    bone_batch::WeaponFields weapon;
    std::uint64_t narrowWeaponID = 0;
    std::uint64_t narrowPartNodes = 0;
    std::uint64_t narrowWeaponDesc = 0;
    bool nodeLoaded = false;
    std::uint64_t nodeWeaponID = 0;
    bool descLoaded = false;
    std::uint64_t descWeaponID = 0;
};

}  // namespace

bool ReadCharacterBonesAtk(std::vector<Character>& characters,
                           const std::vector<size_t>& selected,
                           std::vector<char>* boneReadMask) {
    if (mem::isCr3 || !atk_chain::Available() || selected.empty()) return false;

    const bone_batch::WeaponBlockLayout weaponLayout =
        bone_batch::ResolveWeaponBlockLayout(
            Off.WeaponID, Off.WeaponPartNodes, Off.CurrentModularWeaponDesc);

    static thread_local std::vector<AtkBoneSlot> slots;
    static thread_local std::vector<atk_chain::Item> wave1Items;
    static thread_local std::vector<atk_chain::Result> wave1Results;
    static thread_local std::vector<Wave1Ref> wave1Refs;
    static thread_local std::vector<atk_chain::Item> wave2Items;
    static thread_local std::vector<atk_chain::Result> wave2Results;
    static thread_local std::vector<Wave2Ref> wave2Refs;
    static thread_local std::vector<Wave2Ref> failedWave2Refs;
    static thread_local std::vector<mem::ReadSpec> narrowSpecs;
    static thread_local std::vector<NarrowRef> narrowRefs;

    slots.clear();
    wave1Items.clear();
    wave1Results.clear();
    wave1Refs.clear();
    wave2Items.clear();
    wave2Results.clear();
    wave2Refs.clear();
    failedWave2Refs.clear();
    narrowSpecs.clear();
    narrowRefs.clear();
    slots.reserve(selected.size());
    wave1Items.reserve(selected.size() * 4u);
    wave1Refs.reserve(selected.size() * 4u);
    wave2Items.reserve(selected.size() * 2u);
    wave2Refs.reserve(selected.size() * 2u);

    for (const size_t index : selected) {
        if (index >= characters.size()) continue;
        Character& character = characters[index];
        const bool readWeapon = !character.bIsAI && !character.BisMyTeam &&
            mem::IsValidPointer(character.CurrentWeapon);
        const bool readBones = !character.BisMyTeam &&
            mem::IsValidPointer(character.BoneArray);
        if (!readWeapon && !readBones) continue;

        slots.emplace_back();
        const size_t slotIndex = slots.size() - 1u;
        AtkBoneSlot& slot = slots.back();
        slot.charIndex = index;

        if (readWeapon) {
            const auto addItem = [&](uint64_t address, void* output,
                                     uint32_t length, Wave1Kind kind) {
                atk_chain::Item item{};
                if (!bone_batch::BuildDirectReadItem(address, output, length, &item)) {
                    return;
                }
                wave1Items.push_back(item);
                wave1Refs.push_back(Wave1Ref{ slotIndex, kind });
            };
            if (weaponLayout.valid) {
                slot.weaponBlockAttempted = true;
                addItem(character.CurrentWeapon + weaponLayout.base,
                        slot.weaponBytes, weaponLayout.size,
                        Wave1Kind::WeaponBlock);
            } else {
                addItem(character.CurrentWeapon + Off.WeaponID,
                        &slot.narrowWeaponID, sizeof(slot.narrowWeaponID),
                        Wave1Kind::WeaponId);
                addItem(character.CurrentWeapon + Off.WeaponPartNodes,
                        &slot.narrowPartNodes, sizeof(slot.narrowPartNodes),
                        Wave1Kind::WeaponPartNodes);
                addItem(character.CurrentWeapon + Off.CurrentModularWeaponDesc,
                        &slot.narrowWeaponDesc,
                        sizeof(slot.narrowWeaponDesc), Wave1Kind::WeaponDesc);
            }
        }

        if (readBones) {
            slot.boneAttempted = true;
            if (boneReadMask && index < boneReadMask->size()) {
                (*boneReadMask)[index] = 1;
            }
            atk_chain::Item item{};
            if (bone_batch::BuildDirectReadItem(
                    character.BoneArray, slot.boneBytes,
                    static_cast<uint32_t>(kAtkBoneBlockBytes), &item)) {
                wave1Items.push_back(item);
                wave1Refs.push_back(Wave1Ref{ slotIndex, Wave1Kind::BoneBlock });
            }
        }
    }

    if (wave1Items.empty()) return true;
    wave1Results.resize(wave1Items.size());
    if (!atk_chain::ReadBatch(wave1Items.data(), wave1Items.size(),
                              wave1Results.data())) {
        return false;
    }

    for (size_t i = 0; i < wave1Refs.size(); ++i) {
        if (!bone_batch::ItemCompleted(true, wave1Items[i], wave1Results[i])) {
            continue;
        }
        AtkBoneSlot& slot = slots[wave1Refs[i].slot];
        switch (wave1Refs[i].kind) {
            case Wave1Kind::WeaponBlock: {
                if (bone_batch::ApplyWeaponBlockFields(
                        &slot.weapon,
                        slot.weaponBytes, weaponLayout.size, weaponLayout,
                        Off.WeaponID, Off.WeaponPartNodes,
                        Off.CurrentModularWeaponDesc)) {
                    slot.weaponBlockCompleted = true;
                }
                break;
            }
            case Wave1Kind::WeaponId:
                slot.weapon.ApplyWeaponID(true, slot.narrowWeaponID);
                break;
            case Wave1Kind::WeaponPartNodes:
                slot.weapon.ApplyWeaponPartNodes(true, slot.narrowPartNodes);
                break;
            case Wave1Kind::WeaponDesc:
                slot.weapon.ApplyCurrentWeaponDesc(true, slot.narrowWeaponDesc);
                break;
            case Wave1Kind::BoneBlock:
                slot.boneLoaded = true;
                break;
        }
    }

    // 连续块单项失败的角色统一批量窄读三个武器字段；其余字段保持未加载，
    // 不用零覆盖成功字段。
    narrowSpecs.clear();
    narrowRefs.clear();
    for (size_t slotIndex = 0; slotIndex < slots.size(); ++slotIndex) {
        AtkBoneSlot& slot = slots[slotIndex];
        if (!slot.weaponBlockAttempted || slot.weaponBlockCompleted) continue;
        Character& character = characters[slot.charIndex];
        const auto addNarrow = [&](uint64_t offset, uint64_t* output,
                                   Wave1Kind kind) {
            const uint64_t address = character.CurrentWeapon + offset;
            if (!bone_batch::IsPlausibleUserAddress(address)) return;
            narrowSpecs.push_back(
                mem::ReadSpec{ address, output, sizeof(uint64_t) });
            narrowRefs.push_back(NarrowRef{ slotIndex, kind });
        };
        addNarrow(Off.WeaponID, &slot.narrowWeaponID, Wave1Kind::WeaponId);
        addNarrow(Off.WeaponPartNodes, &slot.narrowPartNodes,
                  Wave1Kind::WeaponPartNodes);
        addNarrow(Off.CurrentModularWeaponDesc, &slot.narrowWeaponDesc,
                  Wave1Kind::WeaponDesc);
    }
    if (!narrowSpecs.empty()) {
        std::unique_ptr<bool[]> narrowOk(new bool[narrowSpecs.size()]());
        mem::ReadBatchChecked(
            narrowSpecs.data(), narrowSpecs.size(), narrowOk.get());
        for (size_t i = 0; i < narrowRefs.size(); ++i) {
            if (!narrowOk[i]) continue;
            AtkBoneSlot& slot = slots[narrowRefs[i].slot];
            switch (narrowRefs[i].kind) {
                case Wave1Kind::WeaponId:
                    slot.weapon.ApplyWeaponID(true, slot.narrowWeaponID);
                    break;
                case Wave1Kind::WeaponPartNodes:
                    slot.weapon.ApplyWeaponPartNodes(true, slot.narrowPartNodes);
                    break;
                case Wave1Kind::WeaponDesc:
                    slot.weapon.ApplyCurrentWeaponDesc(true, slot.narrowWeaponDesc);
                    break;
                default:
                    break;
            }
        }
    }

    for (size_t slotIndex = 0; slotIndex < slots.size(); ++slotIndex) {
        AtkBoneSlot& slot = slots[slotIndex];
        if (!slot.weapon.AnyLoaded()) continue;
        const auto addWave2 = [&](uint64_t address, void* output, bool isDesc) {
            if (!bone_batch::IsPlausibleUserAddress(address)) return;
            atk_chain::Item item{};
            if (!bone_batch::BuildDirectReadItem(
                    address, output, sizeof(std::uint64_t), &item)) {
                return;
            }
            wave2Items.push_back(item);
            wave2Refs.push_back(Wave2Ref{ slotIndex, isDesc, address });
        };
        if (slot.weapon.weaponPartNodesLoaded &&
            bone_batch::ShouldReadNodeWeaponId(slot.weapon.weaponPartNodes)) {
            addWave2(slot.weapon.weaponPartNodes, &slot.nodeWeaponID, false);
        }
        if (slot.weapon.currentWeaponDescLoaded &&
            bone_batch::ShouldReadDescWeaponId(
                slot.weapon.weaponID, slot.weapon.currentWeaponDesc)) {
            addWave2(slot.weapon.currentWeaponDesc +
                         Off.ModularWeaponDescPoorItemId,
                     &slot.descWeaponID, true);
        }
    }

    if (!wave2Items.empty()) {
        wave2Results.resize(wave2Items.size());
        if (!atk_chain::ReadBatch(wave2Items.data(), wave2Items.size(),
                                  wave2Results.data())) {
            return false;
        }
        failedWave2Refs.clear();
        for (size_t i = 0; i < wave2Refs.size(); ++i) {
            if (!bone_batch::ItemCompleted(
                    true, wave2Items[i], wave2Results[i])) {
                failedWave2Refs.push_back(wave2Refs[i]);
                continue;
            }
            AtkBoneSlot& slot = slots[wave2Refs[i].slot];
            if (wave2Refs[i].isDesc) {
                slot.descLoaded = true;
            } else {
                slot.nodeLoaded = true;
            }
        }
        if (!failedWave2Refs.empty()) {
            narrowSpecs.clear();
            narrowSpecs.reserve(failedWave2Refs.size());
            for (const Wave2Ref& ref : failedWave2Refs) {
                if (!bone_batch::IsPlausibleUserAddress(ref.address)) continue;
                AtkBoneSlot& slot = slots[ref.slot];
                uint64_t* output = ref.isDesc ? &slot.descWeaponID
                                              : &slot.nodeWeaponID;
                narrowSpecs.push_back(
                    mem::ReadSpec{ ref.address, output, sizeof(uint64_t) });
            }
            if (!narrowSpecs.empty()) {
                std::unique_ptr<bool[]> retryOk(new bool[narrowSpecs.size()]());
                mem::ReadBatchChecked(
                    narrowSpecs.data(), narrowSpecs.size(), retryOk.get());
                size_t retryIndex = 0;
                for (const Wave2Ref& ref : failedWave2Refs) {
                    if (!bone_batch::IsPlausibleUserAddress(ref.address)) continue;
                    const bool ok = retryOk[retryIndex++];
                    if (!ok) continue;
                    AtkBoneSlot& slot = slots[ref.slot];
                    if (ref.isDesc) {
                        slot.descLoaded = true;
                    } else {
                        slot.nodeLoaded = true;
                    }
                }
            }
        }
    }

    for (AtkBoneSlot& slot : slots) {
        Character& character = characters[slot.charIndex];
        if (slot.weapon.AnyLoaded()) {
            BoneWeaponReadResult result;
            result.loaded = true;
            result.weaponIDLoaded = slot.weapon.weaponIDLoaded;
            result.weaponID = slot.weapon.weaponID;
            result.partNodesLoaded = slot.weapon.weaponPartNodesLoaded;
            result.weaponPartNodes = slot.weapon.weaponPartNodes;
            result.weaponDescLoaded = slot.weapon.currentWeaponDescLoaded;
            result.currentWeaponDesc = slot.weapon.currentWeaponDesc;
            result.nodeLoaded = slot.nodeLoaded;
            result.nodeWeaponID = slot.nodeWeaponID;
            result.descLoaded = slot.descLoaded;
            result.descWeaponID = slot.descWeaponID;
            character.ApplyBoneWeaponResult(result);
        }
        if (slot.boneAttempted) {
            character.DecodeBoneBlock(slot.boneBytes,
                                      slot.boneLoaded ? kAtkBoneBlockBytes : 0u);
        }
    }
    return true;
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

namespace {

static_assert(position_current::InventoryItemIdSequenceOffset ==
                  position_current::InventoryItemIdCategoryOffset +
                      sizeof(std::uint32_t),
              "category and sequence must form one contiguous 8-byte read");

struct PickupIdentityBatch
{
    std::uint64_t itemIdRaw = 0;
    std::uint64_t inventoryGid = 0;
    std::uint64_t itemGid = 0;
    std::uint32_t itemCount = 0;
    std::int32_t quality = 0;
    std::int32_t price = 0;
    bool itemIdOk = false;
    bool inventoryGidOk = false;
    bool itemGidOk = false;
    bool itemCountOk = false;
    bool qualityOk = false;
    bool priceOk = false;
};

bool ReadPickupIdentityBatch(std::uint64_t inventoryItemInfo,
                             bool validateGid, std::uint64_t objaddr,
                             bool tryPlaintextRow, std::uint64_t plaintextRow,
                             PickupIdentityBatch* values)
{
    mem::ReadSpec specs[6] = {};
    bool specOk[6] = {};
    int count = 0;

    const int itemIdIndex = count;
    specs[count++] = {
        inventoryItemInfo + position_current::InventoryItemIdCategoryOffset,
        &values->itemIdRaw, sizeof(values->itemIdRaw)
    };
    const int itemCountIndex = count;
    specs[count++] = {
        inventoryItemInfo + position_current::InventoryItemCountOffset,
        &values->itemCount, sizeof(values->itemCount)
    };

    int inventoryGidIndex = -1;
    int itemGidIndex = -1;
    if (validateGid) {
        inventoryGidIndex = count;
        specs[count++] = {
            objaddr + position_current::PickupInventoryGidOffset,
            &values->inventoryGid, sizeof(values->inventoryGid)
        };
        itemGidIndex = count;
        specs[count++] = {
            inventoryItemInfo + position_current::InventoryItemGidOffset,
            &values->itemGid, sizeof(values->itemGid)
        };
    }

    int qualityIndex = -1;
    int priceIndex = -1;
    if (tryPlaintextRow) {
        qualityIndex = count;
        specs[count++] = {
            plaintextRow + position_current::ItemRowQualityOffset,
            &values->quality, sizeof(values->quality)
        };
        priceIndex = count;
        specs[count++] = {
            plaintextRow + position_current::ItemRowInitialGuidePriceOffset,
            &values->price, sizeof(values->price)
        };
    }

    const bool batchOk = mem::ReadBatchChecked(
        specs, static_cast<size_t>(count), specOk);
    if (!batchOk) {
        // 只重试真正失败的必需字段，推测性的明文行读取失败不能触发身份字段回退。
        // 重试同样合并成一次批读，避免部分失败退化为逐字段同步 ReadEx。
        enum class RetryField : std::uint8_t {
            ItemIdCategory,
            ItemIdSequence,
            ItemCount,
            InventoryGid,
            ItemGid,
        };
        mem::ReadSpec retrySpecs[5] = {};
        RetryField retryFields[5] = {};
        int retryCount = 0;
        const auto addRetry = [&](std::uint64_t address, void* output,
                                  std::uint32_t size, RetryField field) {
            if (retryCount >= 5) return;
            retrySpecs[retryCount] = { address, output, size };
            retryFields[retryCount] = field;
            ++retryCount;
        };

        std::uint32_t category = 0;
        std::uint32_t sequence = 0;
        const bool needItemId = !specOk[itemIdIndex];
        if (needItemId) {
            addRetry(inventoryItemInfo +
                         position_current::InventoryItemIdCategoryOffset,
                     &category, sizeof(category), RetryField::ItemIdCategory);
            addRetry(inventoryItemInfo +
                         position_current::InventoryItemIdSequenceOffset,
                     &sequence, sizeof(sequence), RetryField::ItemIdSequence);
        }
        if (!specOk[itemCountIndex]) {
            addRetry(inventoryItemInfo +
                         position_current::InventoryItemCountOffset,
                     &values->itemCount, sizeof(values->itemCount),
                     RetryField::ItemCount);
        }
        if (validateGid) {
            if (!specOk[inventoryGidIndex]) {
                addRetry(objaddr +
                             position_current::PickupInventoryGidOffset,
                         &values->inventoryGid, sizeof(values->inventoryGid),
                         RetryField::InventoryGid);
            }
            if (!specOk[itemGidIndex]) {
                addRetry(inventoryItemInfo +
                             position_current::InventoryItemGidOffset,
                         &values->itemGid, sizeof(values->itemGid),
                         RetryField::ItemGid);
            }
        }
        if (retryCount > 0) {
            bool retryOk[5] = {};
            mem::ReadBatchChecked(
                retrySpecs, static_cast<size_t>(retryCount), retryOk);
            bool categoryOk = false;
            bool sequenceOk = false;
            for (int retryIndex = 0; retryIndex < retryCount; ++retryIndex) {
                const bool ok = retryOk[retryIndex];
                switch (retryFields[retryIndex]) {
                    case RetryField::ItemIdCategory:
                        categoryOk = ok;
                        break;
                    case RetryField::ItemIdSequence:
                        sequenceOk = ok;
                        break;
                    case RetryField::ItemCount:
                        specOk[itemCountIndex] = ok;
                        break;
                    case RetryField::InventoryGid:
                        specOk[inventoryGidIndex] = ok;
                        break;
                    case RetryField::ItemGid:
                        specOk[itemGidIndex] = ok;
                        break;
                }
            }
            if (needItemId) {
                // 与逐字段 ReadEx 失败归零的语义一致：一侧失败只把该侧归零，
                // 仍由 category/sequence 校验决定条目是否有效。
                values->itemIdRaw =
                    static_cast<std::uint64_t>(categoryOk ? category : 0u) |
                    (static_cast<std::uint64_t>(
                         sequenceOk ? sequence : 0u) << 32);
                specOk[itemIdIndex] = true;
            }
        }
    }

    values->itemIdOk = specOk[itemIdIndex];
    values->itemCountOk = specOk[itemCountIndex];
    values->inventoryGidOk =
        inventoryGidIndex >= 0 && specOk[inventoryGidIndex];
    values->itemGidOk = itemGidIndex >= 0 && specOk[itemGidIndex];
    values->qualityOk = qualityIndex >= 0 && specOk[qualityIndex];
    values->priceOk = priceIndex >= 0 && specOk[priceIndex];
    return true;
}

}  // namespace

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
        pickup_batch::RowCandidateResult lowResult{};
        const bool tryPlaintextRow =
            pickup_batch::CanTryPlaintextPointer(FDFMCommonItemRow);
        const std::uint64_t plaintextRow =
            pickup_batch::PlaintextPointer(FDFMCommonItemRow);
        if (inventoryItemInfo) {
            const bool validateGid =
                mem::IsValidPointer(Objaddr) &&
                inventoryItemInfo ==
                    Objaddr + position_current::PickupItemInfoOffset;
            PickupIdentityBatch values{};
            (void)ReadPickupIdentityBatch(
                inventoryItemInfo, validateGid, Objaddr, tryPlaintextRow,
                plaintextRow, &values);

            const std::uint32_t category =
                static_cast<std::uint32_t>(
                    values.itemIdOk ? values.itemIdRaw & 0xFFFFFFFFULL : 0u);
            const std::uint32_t sequence =
                static_cast<std::uint32_t>(values.itemIdRaw >> 32);
            if (!pickup_batch::IsValidItemId(category, sequence)) {
                Objaddr = 0;
                return;
            }
            if (!pickup_batch::IsValidGidPair(
                    validateGid,
                    values.inventoryGidOk ? values.inventoryGid : 0u,
                    values.itemGidOk ? values.itemGid : 0u)) {
                Objaddr = 0;
                return;
            }
            ItemID = std::to_string(
                pickup_batch::ComposeItemNumber(category, sequence));
            ItemCount = pickup_batch::NormalizeItemCount(
                values.itemCountOk ? values.itemCount : 0u);

            lowResult = pickup_batch::EvaluateRowColumns(
                tryPlaintextRow, plaintextRow,
                values.qualityOk, values.priceOk,
                values.quality, values.price);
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

        pickup_batch::RowCandidateResult chosen = lowResult;
        if (!chosen.valid) {
            // 明文候选未通过时与 ResolveProtectedPointer 一样读取 XOR 解码候选；
            // 两者合并到同一批，避免逐项同步内存读取。
            const std::uint64_t key = GamePositions::ProtectedPointerKey();
            std::uint64_t decodedCandidate = 0;
            const bool decodedTried = pickup_batch::TryDecodedRowCandidate(
                FDFMCommonItemRow, key, &decodedCandidate);

            std::int32_t retryQuality = 0;
            std::int32_t retryPrice = 0;
            std::int32_t decodedQuality = 0;
            std::int32_t decodedPrice = 0;
            mem::ReadSpec specs[4] = {};
            bool specOk[4] = {};
            int count = 0;
            const int retryQualityIndex = tryPlaintextRow ? count : -1;
            if (tryPlaintextRow) {
                specs[count++] = {
                    plaintextRow + position_current::ItemRowQualityOffset,
                    &retryQuality, sizeof(retryQuality)
                };
                specs[count++] = {
                    plaintextRow +
                        position_current::ItemRowInitialGuidePriceOffset,
                    &retryPrice, sizeof(retryPrice)
                };
            }
            const int decodedQualityIndex = decodedTried ? count : -1;
            if (decodedTried) {
                specs[count++] = {
                    decodedCandidate + position_current::ItemRowQualityOffset,
                    &decodedQuality, sizeof(decodedQuality)
                };
                specs[count++] = {
                    decodedCandidate +
                        position_current::ItemRowInitialGuidePriceOffset,
                    &decodedPrice, sizeof(decodedPrice)
                };
            }
            if (count > 0) {
                mem::ReadBatchChecked(
                    specs, static_cast<size_t>(count), specOk);
            }
            const pickup_batch::RowCandidateResult retriedLow =
                pickup_batch::EvaluateRowColumns(
                    tryPlaintextRow, plaintextRow,
                    retryQualityIndex >= 0 && specOk[retryQualityIndex],
                    retryQualityIndex >= 0 && specOk[retryQualityIndex + 1],
                    retryQuality, retryPrice);
            const pickup_batch::RowCandidateResult decodedResult =
                pickup_batch::EvaluateRowColumns(
                    decodedTried, decodedCandidate,
                    decodedQualityIndex >= 0 && specOk[decodedQualityIndex],
                    decodedQualityIndex >= 0 &&
                        specOk[decodedQualityIndex + 1],
                    decodedQuality, decodedPrice);
            chosen = pickup_batch::SelectRowCandidate(
                retriedLow, decodedResult, {});
        }
        FDFMCommonItemRow = chosen.resolvedRow;
        if (chosen.valid && chosen.resolvedRow) {
            Quality = chosen.metadata.quality;
            InitialGuidePrice = chosen.metadata.price;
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

void ReadGroundPickupsBatched(const std::vector<uint64_t>& addresses,
                              std::vector<Pickup>& out)
{
    // 地面物资的逐项刷新原先每项都要同步读取 row 指针、坐标组件和身份字段；
    // 这里把同一刷新周期的物资合并到少量波次中，字段判定与 UpPickupData /
    // UpItemRow 完全一致，仅把单读替换为跨物资批量读取。
    out.clear();
    out.resize(addresses.size());
    if (addresses.empty()) return;

    const bool currentBuild = GamePositions::CurrentBuild();
    const uint64_t rowOffset = currentBuild
        ? position_current::PickupItemRowOffset : Off.FDFMCommonItemRow;

    struct IdentityState {
        std::uint64_t itemIdRaw = 0;
        std::uint64_t inventoryGid = 0;
        std::uint64_t itemGid = 0;
        std::uint32_t itemCount = 0;
        std::int32_t plainQuality = 0;
        std::int32_t plainPrice = 0;
        bool tryPlaintext = false;
        std::uint64_t plaintextRow = 0;
        pickup_batch::RowCandidateResult low{};
        pickup_batch::RowCandidateResult chosen{};
        bool identityValid = false;
        bool decodedTried = false;
        std::uint64_t decodedCandidate = 0;
        std::int32_t retryQuality = 0;
        std::int32_t retryPrice = 0;
        std::int32_t decodedQuality = 0;
        std::int32_t decodedPrice = 0;
        int itemIdIdx = -1;
        int itemCountIdx = -1;
        int invGidIdx = -1;
        int itemGidIdx = -1;
        int plainQualityIdx = -1;
        int plainPriceIdx = -1;
        int retryCategoryIdx = -1;
        int retrySequenceIdx = -1;
        int retryCountIdx = -1;
        int retryInvGidIdx = -1;
        int retryItemGidIdx = -1;
        int retryQualityIdx = -1;
        int retryPriceIdx = -1;
        int decodedQualityIdx = -1;
        int decodedPriceIdx = -1;
        std::uint32_t retryCategory = 0;
        std::uint32_t retrySequence = 0;
        int legacyFnameIdx = -1;
        int legacyPriceIdx = -1;
        int legacyQualityIdx = -1;
        std::int32_t legacyFname = 0;
        std::uint32_t legacyPrice = 0;
        std::uint32_t legacyQuality = 0;
    };
    struct Work {
        uint64_t addr = 0;
        uint64_t rowRaw = 0;
        bool addrValid = false;
        int rowIdx = -1;
        Pickup pickup;
        IdentityState id;
    };

    static thread_local std::vector<Work> works;
    static thread_local std::vector<mem::ReadSpec> specs;
    static thread_local std::vector<FVector> positions;
    works.assign(addresses.size(), Work{});
    for (size_t i = 0; i < addresses.size(); ++i) {
        Work& w = works[i];
        w.addr = addresses[i];
        w.addrValid = mem::IsValidPointer(w.addr);
        w.pickup = Pickup(w.addr);
        w.pickup.Objaddr = w.addr;
        w.pickup.FDFMCommonItemRow = 0;
        w.pickup.RelativeLocation = FVector{ 0.f, 0.f, 0.f };
        if (!w.addrValid) w.pickup.Objaddr = 0;
    }

    // 第 1 波：row 指针。
    specs.clear();
    for (auto& w : works) {
        if (!w.addrValid) continue;
        w.rowIdx = static_cast<int>(specs.size());
        specs.push_back({w.addr + rowOffset, &w.rowRaw, sizeof(w.rowRaw)});
    }
    if (!specs.empty()) {
        std::unique_ptr<bool[]> rowOk(new bool[specs.size()]());
        mem::ReadBatchChecked(specs.data(), specs.size(), rowOk.get());
        for (auto& w : works) {
            if (!w.addrValid) continue;
            if (w.rowIdx < 0 || !rowOk[w.rowIdx]) w.rowRaw = 0;
            w.pickup.FDFMCommonItemRow = w.rowRaw;
        }
    }

    // 坐标解码：所有过期物资共用一次协作 Fiber 调度，把各自的分散读合并为
    // 共享链式波次，同时保持加密坐标与回退顺序不变。
    static thread_local std::vector<size_t> positionIndices;
    positionIndices.clear();
    for (size_t i = 0; i < works.size(); ++i) {
        if (works[i].addrValid) positionIndices.push_back(i);
    }
    if (!positionIndices.empty()) {
        positions.assign(positionIndices.size(), FVector{ 0.f, 0.f, 0.f });
        GamePositions::RunCooperativePositionDecode(
            positionIndices.size(), [&](size_t slot) {
                const size_t index = positionIndices[slot];
                positions[slot] = FVector{ 0.f, 0.f, 0.f };
                GamePositions::ReadActor(works[index].addr, positions[slot]);
            });
        for (size_t slot = 0; slot < positionIndices.size(); ++slot) {
            works[positionIndices[slot]].pickup.RelativeLocation = positions[slot];
        }
    }

    // 旧构建布局：row + 0x10 名称索引、初始指导价与品质一次批读覆盖。
    if (!currentBuild) {
        specs.clear();
        for (auto& w : works) {
            if (!w.addrValid) continue;
            if (!w.rowRaw || !mem::IsValidPointer(w.rowRaw)) continue;
            w.id.legacyFnameIdx = static_cast<int>(specs.size());
            specs.push_back({w.rowRaw + 0x10u, &w.id.legacyFname,
                             sizeof(w.id.legacyFname)});
            w.id.legacyPriceIdx = static_cast<int>(specs.size());
            specs.push_back({w.rowRaw + Off.InitialGuidePrice,
                             &w.id.legacyPrice, sizeof(w.id.legacyPrice)});
            w.id.legacyQualityIdx = static_cast<int>(specs.size());
            specs.push_back({w.rowRaw + Off.Quality,
                             &w.id.legacyQuality, sizeof(w.id.legacyQuality)});
        }
        std::unique_ptr<bool[]> legacyOk;
        if (!specs.empty()) {
            legacyOk.reset(new bool[specs.size()]());
            mem::ReadBatchChecked(specs.data(), specs.size(), legacyOk.get());
        }
        for (auto& w : works) {
            if (!w.addrValid) continue;
            Pickup& p = w.pickup;
            const bool fnameOk = w.id.legacyFnameIdx >= 0 && legacyOk &&
                                 legacyOk[w.id.legacyFnameIdx];
            p.ItemID = GetFname(fnameOk ? w.id.legacyFname : 0);
            if (p.ItemID != "None" && p.ItemID.length() <= 15) {
                const Item itemData = GetItemData(p.ItemID, ItemMap);
                p.Quality = itemData.Quality;
                p.Image = itemData.ItemImage;
                p.Name = itemData.ItemName;
                const bool priceOk = w.id.legacyPriceIdx >= 0 && legacyOk &&
                                     legacyOk[w.id.legacyPriceIdx];
                p.InitialGuidePrice = static_cast<int32_t>(
                    priceOk ? w.id.legacyPrice : 0u);
                if (p.Name == u8"未录入") {
                    const bool qualityOk =
                        w.id.legacyQualityIdx >= 0 && legacyOk &&
                        legacyOk[w.id.legacyQualityIdx];
                    p.Quality = static_cast<int32_t>(
                        qualityOk ? w.id.legacyQuality : 0u);
                    p.Name += p.ItemID;
                }
            } else {
                p.Objaddr = 0;
            }
        }
    } else {
        // 第 2 波：InventoryItemInfo 身份字段 + 明文 row 候选品质/价格。
        specs.clear();
        for (auto& w : works) {
            if (!w.addrValid) continue;
            const uint64_t info = w.addr + position_current::PickupItemInfoOffset;
            IdentityState& id = w.id;
            id.tryPlaintext = pickup_batch::CanTryPlaintextPointer(w.rowRaw);
            id.plaintextRow = id.tryPlaintext
                ? pickup_batch::PlaintextPointer(w.rowRaw) : 0;
            id.itemIdIdx = static_cast<int>(specs.size());
            specs.push_back(
                {info + position_current::InventoryItemIdCategoryOffset,
                 &id.itemIdRaw, sizeof(id.itemIdRaw)});
            id.invGidIdx = static_cast<int>(specs.size());
            specs.push_back({w.addr + position_current::PickupInventoryGidOffset,
                             &id.inventoryGid, sizeof(id.inventoryGid)});
            id.itemGidIdx = static_cast<int>(specs.size());
            specs.push_back(
                {info + position_current::InventoryItemGidOffset,
                 &id.itemGid, sizeof(id.itemGid)});
            id.itemCountIdx = static_cast<int>(specs.size());
            specs.push_back(
                {info + position_current::InventoryItemCountOffset,
                 &id.itemCount, sizeof(id.itemCount)});
            if (id.tryPlaintext) {
                id.plainQualityIdx = static_cast<int>(specs.size());
                specs.push_back(
                    {id.plaintextRow + position_current::ItemRowQualityOffset,
                     &id.plainQuality, sizeof(id.plainQuality)});
                id.plainPriceIdx = static_cast<int>(specs.size());
                specs.push_back(
                    {id.plaintextRow +
                         position_current::ItemRowInitialGuidePriceOffset,
                     &id.plainPrice, sizeof(id.plainPrice)});
            }
        }
        std::unique_ptr<bool[]> idOk;
        bool idBatchOk = true;
        if (!specs.empty()) {
            idOk.reset(new bool[specs.size()]());
            idBatchOk = mem::ReadBatchChecked(specs.data(), specs.size(),
                                              idOk.get());
        }

        // 第 2 波失败项回退：只重读失败的必需身份字段，并跨全部物资合并
        // 成一次批读；推测性的明文元数据失败不触发身份字段回退。
        std::unique_ptr<bool[]> retryOk;
        if (!idBatchOk) {
            specs.clear();
            for (auto& w : works) {
                if (!w.addrValid) continue;
                const uint64_t info =
                    w.addr + position_current::PickupItemInfoOffset;
                IdentityState& id = w.id;
                if (id.itemIdIdx < 0 || !idOk[id.itemIdIdx]) {
                    id.retryCategoryIdx = static_cast<int>(specs.size());
                    specs.push_back(
                        {info + position_current::
                                    InventoryItemIdCategoryOffset,
                         &id.retryCategory, sizeof(id.retryCategory)});
                    id.retrySequenceIdx = static_cast<int>(specs.size());
                    specs.push_back(
                        {info + position_current::
                                    InventoryItemIdSequenceOffset,
                         &id.retrySequence, sizeof(id.retrySequence)});
                }
                if (id.itemCountIdx >= 0 && !idOk[id.itemCountIdx]) {
                    id.retryCountIdx = static_cast<int>(specs.size());
                    specs.push_back(
                        {info + position_current::InventoryItemCountOffset,
                         &id.itemCount, sizeof(id.itemCount)});
                }
                if (id.invGidIdx >= 0 && !idOk[id.invGidIdx]) {
                    id.retryInvGidIdx = static_cast<int>(specs.size());
                    specs.push_back(
                        {w.addr + position_current::PickupInventoryGidOffset,
                         &id.inventoryGid, sizeof(id.inventoryGid)});
                }
                if (id.itemGidIdx >= 0 && !idOk[id.itemGidIdx]) {
                    id.retryItemGidIdx = static_cast<int>(specs.size());
                    specs.push_back(
                        {info + position_current::InventoryItemGidOffset,
                         &id.itemGid, sizeof(id.itemGid)});
                }
            }
            if (!specs.empty()) {
                retryOk.reset(new bool[specs.size()]());
                mem::ReadBatchChecked(specs.data(), specs.size(),
                                      retryOk.get());
            }
            for (auto& w : works) {
                if (!w.addrValid) continue;
                IdentityState& id = w.id;
                if (id.itemIdIdx >= 0 && !idOk[id.itemIdIdx]) {
                    const bool categoryOk = id.retryCategoryIdx >= 0 &&
                                            retryOk &&
                                            retryOk[id.retryCategoryIdx];
                    const bool sequenceOk = id.retrySequenceIdx >= 0 &&
                                            retryOk &&
                                            retryOk[id.retrySequenceIdx];
                    id.itemIdRaw =
                        static_cast<std::uint64_t>(
                            categoryOk ? id.retryCategory : 0u) |
                        (static_cast<std::uint64_t>(
                             sequenceOk ? id.retrySequence : 0u) << 32);
                    // 与逐字段 ReadEx 一致：一侧失败只把该侧归零，
                    // 后续仍由 category/sequence 校验决定条目是否有效。
                    idOk[id.itemIdIdx] = true;
                }
                if (id.itemCountIdx >= 0 && !idOk[id.itemCountIdx]) {
                    const bool ok = id.retryCountIdx >= 0 && retryOk &&
                                    retryOk[id.retryCountIdx];
                    idOk[id.itemCountIdx] = ok;
                    if (!ok) id.itemCount = 0;
                }
                if (id.invGidIdx >= 0 && !idOk[id.invGidIdx]) {
                    const bool ok = id.retryInvGidIdx >= 0 && retryOk &&
                                    retryOk[id.retryInvGidIdx];
                    idOk[id.invGidIdx] = ok;
                    if (!ok) id.inventoryGid = 0;
                }
                if (id.itemGidIdx >= 0 && !idOk[id.itemGidIdx]) {
                    const bool ok = id.retryItemGidIdx >= 0 && retryOk &&
                                    retryOk[id.retryItemGidIdx];
                    idOk[id.itemGidIdx] = ok;
                    if (!ok) id.itemGid = 0;
                }
            }
        }

        // 身份校验与明文元数据候选评估。
        bool anyLowInvalid = false;
        for (auto& w : works) {
            if (!w.addrValid) continue;
            IdentityState& id = w.id;
            const bool itemIdOk = id.itemIdIdx >= 0 && idOk[id.itemIdIdx];
            const std::uint32_t category = static_cast<std::uint32_t>(
                itemIdOk ? id.itemIdRaw & 0xFFFFFFFFULL : 0u);
            const std::uint32_t sequence = static_cast<std::uint32_t>(
                itemIdOk ? id.itemIdRaw >> 32 : 0u);
            if (!pickup_batch::IsValidItemId(category, sequence)) {
                w.pickup.Objaddr = 0;
                continue;
            }
            const bool invGidOk = id.invGidIdx >= 0 && idOk[id.invGidIdx];
            const bool itemGidOk = id.itemGidIdx >= 0 && idOk[id.itemGidIdx];
            if (!pickup_batch::IsValidGidPair(
                    true, invGidOk ? id.inventoryGid : 0u,
                    itemGidOk ? id.itemGid : 0u)) {
                w.pickup.Objaddr = 0;
                continue;
            }
            w.pickup.ItemID = std::to_string(
                pickup_batch::ComposeItemNumber(category, sequence));
            const bool countOk = id.itemCountIdx >= 0 && idOk[id.itemCountIdx];
            w.pickup.ItemCount = pickup_batch::NormalizeItemCount(
                countOk ? id.itemCount : 0u);
            id.identityValid = true;
            id.low = pickup_batch::EvaluateRowColumns(
                id.tryPlaintext, id.plaintextRow,
                id.plainQualityIdx >= 0 && idOk[id.plainQualityIdx],
                id.plainPriceIdx >= 0 && idOk[id.plainPriceIdx],
                id.plainQuality, id.plainPrice);
            id.chosen = id.low;
            if (!id.low.valid) anyLowInvalid = true;
        }

        // 第 3 波：明文候选未通过时，与 ResolveProtectedPointer 顺序一致，
        // 同波携带明文重试与 XOR 解码候选，跨全部物资合并读取。
        if (anyLowInvalid) {
            const std::uint64_t key = GamePositions::ProtectedPointerKey();
            specs.clear();
            for (auto& w : works) {
                if (!w.addrValid || !w.id.identityValid || w.id.low.valid)
                    continue;
                IdentityState& id = w.id;
                if (id.tryPlaintext) {
                    id.retryQualityIdx = static_cast<int>(specs.size());
                    specs.push_back(
                        {id.plaintextRow +
                             position_current::ItemRowQualityOffset,
                         &id.retryQuality, sizeof(id.retryQuality)});
                    id.retryPriceIdx = static_cast<int>(specs.size());
                    specs.push_back(
                        {id.plaintextRow +
                             position_current::ItemRowInitialGuidePriceOffset,
                         &id.retryPrice, sizeof(id.retryPrice)});
                }
                id.decodedTried = pickup_batch::TryDecodedRowCandidate(
                    w.rowRaw, key, &id.decodedCandidate);
                if (id.decodedTried) {
                    id.decodedQualityIdx = static_cast<int>(specs.size());
                    specs.push_back(
                        {id.decodedCandidate +
                             position_current::ItemRowQualityOffset,
                         &id.decodedQuality, sizeof(id.decodedQuality)});
                    id.decodedPriceIdx = static_cast<int>(specs.size());
                    specs.push_back(
                        {id.decodedCandidate +
                             position_current::
                                 ItemRowInitialGuidePriceOffset,
                         &id.decodedPrice, sizeof(id.decodedPrice)});
                }
            }
            std::unique_ptr<bool[]> decodedOk;
            if (!specs.empty()) {
                decodedOk.reset(new bool[specs.size()]());
                mem::ReadBatchChecked(specs.data(), specs.size(),
                                      decodedOk.get());
            }
            for (auto& w : works) {
                if (!w.addrValid || !w.id.identityValid || w.id.low.valid)
                    continue;
                IdentityState& id = w.id;
                const pickup_batch::RowCandidateResult retriedLow =
                    pickup_batch::EvaluateRowColumns(
                        id.tryPlaintext, id.plaintextRow,
                        id.retryQualityIdx >= 0 && decodedOk &&
                            decodedOk[id.retryQualityIdx],
                        id.retryPriceIdx >= 0 && decodedOk &&
                            decodedOk[id.retryPriceIdx],
                        id.retryQuality, id.retryPrice);
                const pickup_batch::RowCandidateResult decodedResult =
                    pickup_batch::EvaluateRowColumns(
                        id.decodedTried, id.decodedCandidate,
                        id.decodedQualityIdx >= 0 && decodedOk &&
                            decodedOk[id.decodedQualityIdx],
                        id.decodedPriceIdx >= 0 && decodedOk &&
                            decodedOk[id.decodedPriceIdx],
                        id.decodedQuality, id.decodedPrice);
                id.chosen = pickup_batch::SelectRowCandidate(
                    retriedLow, decodedResult, {});
            }
        }

        // 与 UpItemRow 相同的名称/价值回填。
        for (auto& w : works) {
            if (!w.addrValid || !w.id.identityValid) continue;
            Pickup& p = w.pickup;
            const Item itemData = GetItemData(p.ItemID, ItemMap);
            p.Name = itemData.ItemName;
            p.Image = itemData.ItemImage;
            p.Quality = itemData.Quality;
            p.InitialGuidePrice = itemData.InitialGuidePrice;
            if (p.Name == u8"未录入") p.Name += p.ItemID;
            p.FDFMCommonItemRow = w.id.chosen.resolvedRow;
            if (w.id.chosen.valid && w.id.chosen.resolvedRow) {
                p.Quality = w.id.chosen.metadata.quality;
                p.InitialGuidePrice = w.id.chosen.metadata.price;
            }
        }
    }

    for (size_t i = 0; i < works.size(); ++i)
        out[i] = std::move(works[i].pickup);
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
    return GamePositions::ReadMeshBounds(meshComponent, out);
}

namespace {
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
        if (GamePositions::ReadReplicatedLocation(task.actor, replicated)) {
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
        if (GamePositions::ReadReplicatedLocation(task.actor, replicated)) {
            position = replicated;
            if (haveMeshZ) position.Z = meshZ;
        }
    }
    result.resolved = meshOk;
    result.haveMeshZ = haveMeshZ;
    result.meshZ = meshZ;
    result.position = position;
}

}  // namespace

void DecodeCharacterPositions(const std::vector<CharacterDecodeTask>& tasks,
                              std::vector<CharacterDecodeResult>& results) {
    results.assign(tasks.size(), CharacterDecodeResult{});
    if (tasks.empty()) return;

    std::vector<std::size_t> decodeIndices;
    decodeIndices.reserve(tasks.size());
    for (std::size_t i = 0; i < tasks.size(); ++i) {
        if (tasks[i].needDecode) decodeIndices.push_back(i);
    }
    if (decodeIndices.empty()) return;

    // 单线程协作调度：每个玩家在内存读取点挂起，调度器把同一轮的分散链式
    // 请求合并成共享 READ_CHAIN，再恢复对应玩家继续解密。
    GamePositions::RunCooperativePositionDecode(
        decodeIndices.size(), [&](std::size_t slot) {
            const std::size_t index = decodeIndices[slot];
            try {
                DecodeOneCharacterPosition(tasks[index], results[index]);
            } catch (...) {
                results[index] = CharacterDecodeResult{};
                results[index].ran = true;
                results[index].triedReplicated = true;
            }
        });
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
            if (GamePositions::ReadReplicatedLocation(Objaddr, repl)) {
                out = repl;
                return true;
            }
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
            // The cooperative decode batch resolved all live sources for this
            // player. Only per-character cached/raw fallback remains here.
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
                if (GamePositions::ReadReplicatedLocation(Objaddr, replicated)) {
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
            if (GamePositions::ReadReplicatedLocation(Objaddr, replicated)) {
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

void Character::ApplyBoneWeaponResult(const BoneWeaponReadResult& result)
{
    if (!result.loaded) return;
    if (result.partNodesLoaded) {
        WeaponPartNodes = bone_batch::MaskUserPointer(result.weaponPartNodes);
    }
    if (result.weaponDescLoaded) {
        CurrentWeaponDesc =
            bone_batch::MaskUserPointer(result.currentWeaponDesc);
    }
    if (result.weaponIDLoaded || result.nodeLoaded || result.descLoaded) {
        const std::uint64_t baseID =
            result.weaponIDLoaded ? result.weaponID : 0u;
        WeaponID = bone_batch::ResolveWeaponId(
            baseID, result.nodeLoaded, result.nodeWeaponID,
            result.descLoaded, result.descWeaponID);
    }
}

void Character::DecodeBoneBlock(const std::uint8_t* boneBlock,
                                size_t boneBlockBytes)
{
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
            // [骨骼读取校验] 整块读取 65 根骨骼（1 个 scatter item），取用其中 19 根；
            // 读失败/非有限值/塌到世界原点 → 回退该骨点上一帧有效值，杜绝垃圾骨骼=闪。
            static std::unordered_map<uint64_t, std::array<FVector,19>> g_boneHist;
            static std::unordered_map<uint64_t, std::array<bool,19>>    g_boneHistOk;
            std::array<FVector,19> _cur; std::array<bool,19> _curOk{};
            auto _hit = g_boneHist.find(Objaddr);
            const bool haveBoneBlock = boneBlock &&
                boneBlockBytes >= sizeof(FTransform) * bone_batch::kBoneCount;
            for (size_t i = 0; i < BoneID.size() && i < 19; i++)
            {
                FTransform bone{};
                bool _boneRead = false;
                if (haveBoneBlock && BoneID[i] >= 0 &&
                    static_cast<uint32_t>(BoneID[i]) < bone_batch::kBoneCount) {
                    std::memcpy(&bone,
                                boneBlock + static_cast<size_t>(BoneID[i]) *
                                                sizeof(FTransform),
                                sizeof(FTransform));
                    _boneRead = true;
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

void Character::Bone_Read(VMMDLL_SCATTER_HANDLE Handle, FTransform* boneBlock,
                          std::uint8_t* weaponBlock, size_t weaponBlockBytes)
{
    // VMM scatter 回退路径：从已执行的 scatter 请求取回武器/骨骼块，再进入
    // 与 ATK 批读共用的解析和解码逻辑；武器依赖读取合并为一次小批量请求。
    if (!bIsAI && !BisMyTeam)
    {
        BoneWeaponReadResult result;
        bone_batch::WeaponFields fields;
        const bone_batch::WeaponBlockLayout layout =
            bone_batch::ResolveWeaponBlockLayout(
                Off.WeaponID, Off.WeaponPartNodes, Off.CurrentModularWeaponDesc);
        if (weaponBlock && layout.valid &&
            weaponBlockBytes >= layout.size &&
            mem::IsValidPointer(CurrentWeapon)) {
            DWORD weaponRead = 0;
            mem::scatterRead(Handle, CurrentWeapon + layout.base,
                             static_cast<DWORD>(layout.size), weaponBlock,
                             &weaponRead);
            if (weaponRead == layout.size) {
                bone_batch::ApplyWeaponBlockFields(
                    &fields, weaponBlock,
                    static_cast<uint32_t>(layout.size), layout,
                    Off.WeaponID, Off.WeaponPartNodes,
                    Off.CurrentModularWeaponDesc);
            }
        }
        if (!fields.AnyLoaded() && mem::IsValidPointer(CurrentWeapon)) {
            uint64_t values[3] = {};
            mem::ReadSpec specs[3] = {
                { CurrentWeapon + Off.WeaponID,
                  &values[0], sizeof(values[0]) },
                { CurrentWeapon + Off.WeaponPartNodes,
                  &values[1], sizeof(values[1]) },
                { CurrentWeapon + Off.CurrentModularWeaponDesc,
                  &values[2], sizeof(values[2]) },
            };
            bool ok[3] = { false, false, false };
            mem::ReadBatchChecked(specs, 3, ok);
            fields.ApplyWeaponID(ok[0], values[0]);
            fields.ApplyWeaponPartNodes(ok[1], values[1]);
            fields.ApplyCurrentWeaponDesc(ok[2], values[2]);
        }
        if (fields.AnyLoaded()) {
            result.loaded = true;
            result.weaponIDLoaded = fields.weaponIDLoaded;
            result.weaponID = fields.weaponID;
            result.partNodesLoaded = fields.weaponPartNodesLoaded;
            result.weaponPartNodes = fields.weaponPartNodes;
            result.weaponDescLoaded = fields.currentWeaponDescLoaded;
            result.currentWeaponDesc = fields.currentWeaponDesc;

            uint64_t nodeWeaponId = 0;
            uint64_t descWeaponId = 0;
            mem::ReadSpec tail[2] = {};
            bool tailOk[2] = { false, false };
            int nodeIndex = -1;
            int descIndex = -1;
            int tailCount = 0;
            if (fields.weaponPartNodesLoaded && fields.weaponPartNodes) {
                nodeIndex = tailCount;
                tail[tailCount++] = { fields.weaponPartNodes, &nodeWeaponId,
                                      sizeof(nodeWeaponId) };
            }
            if (!fields.weaponID && fields.currentWeaponDescLoaded &&
                fields.currentWeaponDesc) {
                descIndex = tailCount;
                tail[tailCount++] = {
                    fields.currentWeaponDesc + Off.ModularWeaponDescPoorItemId,
                    &descWeaponId, sizeof(descWeaponId)
                };
            }
            if (tailCount > 0) {
                mem::ReadBatchChecked(tail, static_cast<size_t>(tailCount), tailOk);
                if (nodeIndex >= 0 && tailOk[nodeIndex] && nodeWeaponId) {
                    result.nodeLoaded = true;
                    result.nodeWeaponID = nodeWeaponId;
                }
                if (descIndex >= 0 && tailOk[descIndex]) {
                    result.descLoaded = true;
                    result.descWeaponID = descWeaponId;
                }
            }
            ApplyBoneWeaponResult(result);
        }
    }

    bool haveBoneBlock = false;
    if (!BisMyTeam && boneBlock) {
        DWORD blockBytes = 0;
        mem::scatterRead(Handle, BoneArray,
                         static_cast<DWORD>(sizeof(FTransform) * bone_batch::kBoneCount),
                         reinterpret_cast<PBYTE>(boneBlock), &blockBytes);
        haveBoneBlock = blockBytes == sizeof(FTransform) * bone_batch::kBoneCount;
    }
    DecodeBoneBlock(reinterpret_cast<const std::uint8_t*>(boneBlock),
                    haveBoneBlock ? sizeof(FTransform) * bone_batch::kBoneCount : 0u);
}











