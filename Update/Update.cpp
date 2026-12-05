#include <unordered_map>
#include "Update.h"
#include "../Function/Function.h"
#include "../Read/Coordinates.h"
#include "../Read/CoordinateReader.hpp"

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

// [血量/存活持久缓存] Character 每帧重建且 LOD(SkipDecode) 帧不读血量 -> CurHealth 默认0 -> 血条空闪。
// 用 Objaddr 持久化上次有效值：SkipDecode 分支恢复，正常分支更新。
static std::unordered_map<uint64_t, float> g_healthCache;
static std::unordered_map<uint64_t, float> g_aliveCache;
static std::unordered_map<uint64_t, float> g_deathCache;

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
std::shared_mutex CamLock;   // 保护 GData::ACamera / GData::AMatrix 的发布与读取(相机双缓冲)

std::vector<GActor> AFPrt;
std::vector < uint64_t> PackBoxlevel;
std::vector<uintptr_t> ValidArrayAddrs;
std::vector<int> ValidArrayCounts;

bool CheckClassName(
    const std::string& ClassName,
    const std::vector<char>& requiredOrder,
    size_t maxOffset // 允许字符间隔的阈值（最大相距 maxOffset 个字符）
) {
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
    std::vector<Pickup> APickup;
    std::vector<Pickup> ADbug;
    std::vector<Box> ABox;
    std::vector<Box> ADBox;
    std::vector<CodedLock> ACodedLock;
    std::vector<Exit> AExit;
    std::vector<Character> DrawACharacter;
    std::vector<Box> DrawABox;
    std::vector<Box> DrawADBox;
    uint64_t PlayerController;
    uint64_t APawn;
    Character LPlayere;
    GameData Game;
    uint64_t LastWeaponGUID;
    uint64_t LastWeaponID;
    float LastBulletSpeed = 5000;
    uint64_t FCameraCacheEntry;
    FMinimalViewInfo ACamera;
    uint64_t MatrixPrt;
    FMatrix AMatrix;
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
    if (EncLevel < 0x20 && _bittest(&open_enc, EncLevel))
    {
        func_index += EncLevel;
        func_index = (func_index > 0xC9) ? 200 : func_index;

        // 计算函数指针地址
        uint64_t func_addr = Base + (开关.国际服 ? 0x12809790 : 0x1264AEB0) + func_index * 8;
        uint64_t func_ptr = mem::ReadEx<uint64_t>(func_addr);

        // 申请可执行内存
        PVOID shellcode = VirtualAlloc(nullptr, 64, MEM_COMMIT, PAGE_EXECUTE_READWRITE);
        if (!shellcode) {
            // 处理分配失败
            return AULevel;
        }

        // 复制函数代码到可执行内存
        mem::Read(func_ptr, shellcode, 64);

        // 定义并调用函数
        using DecryptFunc = uint64_t(__fastcall*)(int);
        DecryptFunc pDecrypt = reinterpret_cast<DecryptFunc>(shellcode);
        uint64_t decryptionKey = pDecrypt(enc_param);

        // 清理内存
        VirtualFree(shellcode, 0, MEM_RELEASE);

        // 应用解密结果
        AULevel ^= decryptionKey;
    }
    return AULevel;
}

void GameData::UpdateData(uintptr_t Base)
{
    //刷新数据
    UpOff();
    //开关.调试模式 = true;
    const bool current = GameCoordinates::CurrentBuild();
    uintptr_t _prefetchGameInstance = 0;
    if (current) {
        if (!mem::Read(Base + Off.Uworld, &Uworld, sizeof(Uworld))) Uworld = 0;
        GameCoordinates::SetWorld(Uworld);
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
        ADFMGameState = _gs & 0xFFFFFFFFFFULL;
        _prefetchGameInstance = _gi & 0xFFFFFFFFFFULL;
        ULevels = _lv; ULevelsCount = _lvc;
    } else {
        Uworld = mem::ReadEx<uintptr_t>(Base + Off.Uworld);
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
    uintptr_t LocalPlayers = mem::ReadEx<uintptr_t>(GameInstance + Off.LocalPlayers) & 0xFFFFFFFFFFULL;
    uintptr_t UPlayer = mem::ReadEx<uintptr_t>(LocalPlayers + Off.UPlayer) & 0xFFFFFFFFFFULL;

    GData::PlayerController = mem::ReadEx<uintptr_t>(UPlayer + Off.PlayerController) & 0xFFFFFFFFFFULL;
    if (!mem::IsValidPointer(GData::PlayerController) || (!current && 开关.已加密))
    {
        auto ServerConnection = mem::ReadEx<uintptr_t>(NetDriver + Off.ServerConnection) & 0xFFFFFFFFFFULL;
        GData::PlayerController = mem::ReadEx<uintptr_t>(ServerConnection + Off.PlayerController) & 0xFFFFFFFFFFULL;
    }

    GData::APawn = mem::ReadEx<uintptr_t>(GData::PlayerController + Off.APawn) & 0xFFFFFFFFFFULL;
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
        static auto lastDbg = std::chrono::steady_clock::now();
        auto nowDbg = std::chrono::steady_clock::now();
        if (nowDbg - lastDbg >= std::chrono::seconds(3)) {
            printf("[SCENE] 场景=%d pawn=%s PC=0x%llX APawn=0x%llX 靶场=%d 地图=%s\n",
                scene, pawnCls.c_str(),
                (unsigned long long)GData::PlayerController, (unsigned long long)GData::APawn,
                (int)开关.靶场, 开关.当前地图.c_str());
            fflush(stdout); lastDbg = nowDbg;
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

    HealthComp = l0.HealthComp & 0xFFFFFFFFFFULL;
    APlayerState = l0.APlayerState & 0xFFFFFFFFFFULL;
    BlackBoard = l0.BlackBoard & 0xFFFFFFFFFFULL;
    USkeletalMeshComponent = l0.USkeletalMeshComponent & 0xFFFFFFFFFFULL;
    CharacterEquip = l0.CharacterEquip & 0xFFFFFFFFFFULL;
    CharacterMovement = l0.CharacterMovement & 0xFFFFFFFFFFULL;
    RootComponent = GameCoordinates::CurrentBuild() ? (l0.Root & 0xFFFFFFFFFFULL) : l0.Root;
    AICharacterTags = l0.AICharacterTags & 0xFFFFFFFFFFULL;
    bIsAI = !mem::IsValidPointer(APlayerState);

    struct L1Fields {
        uintptr_t GPAttributeSetHealth, EquipedArmorInfoArray, PlayerNamePtr;
        int cotne;
        int EquipedArmorInfoArrayCount;
        bool bFinishGame;
        DWORD32 TeamId, camp;
        int HeroID;
        uint8_t AITags;
    } l1{};
    std::vector<mem::ReadSpec> r1;
    r1.reserve(8);
    r1.push_back({ HealthComp + Off.GPAttributeSetHealth, &l1.GPAttributeSetHealth, sizeof(uintptr_t) });
    r1.push_back({ CharacterEquip + Off.EquipedArmorInfoArray, &l1.EquipedArmorInfoArray, sizeof(uintptr_t) });
    r1.push_back({ CharacterEquip + Off.EquipedArmorInfoArray + 0x8, &l1.EquipedArmorInfoArrayCount, sizeof(int) });
    r1.push_back({ USkeletalMeshComponent + Off.BoneArray + 0x8, &l1.cotne, sizeof(int) });
    if (!bIsAI) {
        r1.push_back({ APlayerState + Off.bFinishGame, &l1.bFinishGame, sizeof(bool) });
        r1.push_back({ APlayerState + Off.TeamId, &l1.TeamId, sizeof(DWORD32) });
        r1.push_back({ APlayerState + Off.camp, &l1.camp, sizeof(DWORD32) });
        r1.push_back({ APlayerState + Off.HeroID, &l1.HeroID, sizeof(int) });
        if (APlayerState) r1.push_back({ APlayerState + Off.PlayerNamePrivate, &l1.PlayerNamePtr, sizeof(uintptr_t) });
    } else {
        r1.push_back({ AICharacterTags, &l1.AITags, sizeof(uint8_t) });
    }
    mem::ReadBatch(r1.data(), r1.size());

    GPAttributeSetHealth = l1.GPAttributeSetHealth & 0xFFFFFFFFFFULL;
    EquipedArmorInfoArray = l1.EquipedArmorInfoArray & 0xFFFFFFFFFFULL;
    EquipedArmorInfoArray_Count = l1.EquipedArmorInfoArrayCount;
    cotne = l1.cotne;

    if (!bIsAI) {
        bFinishGame = l1.bFinishGame;
        if (bFinishGame) this->Objaddr = 0;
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
        float IsAlive, MaxHealth, ArmorHP0, ArmorHP1, BodyArmorAttr, HelmetArmorAttr;
        uint64_t armor0, armor1;
        uint8_t armorType0, armorType1, armorLevel0, armorLevel1;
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
        if (EquipedArmorInfoArray) {
            r2.push_back({ EquipedArmorInfoArray + kArmorInfoType, &l2.armorType0, sizeof(uint8_t) });
            r2.push_back({ EquipedArmorInfoArray + kArmorInfoSize + kArmorInfoType, &l2.armorType1, sizeof(uint8_t) });
            r2.push_back({ EquipedArmorInfoArray + kArmorInfoItemID, &l2.armor0, sizeof(uint64_t) });
            r2.push_back({ EquipedArmorInfoArray + kArmorInfoSize + kArmorInfoItemID, &l2.armor1, sizeof(uint64_t) });
            r2.push_back({ EquipedArmorInfoArray + kArmorInfoArmorHP, &l2.ArmorHP0, sizeof(float) });
            r2.push_back({ EquipedArmorInfoArray + kArmorInfoSize + kArmorInfoArmorHP, &l2.ArmorHP1, sizeof(float) });
            r2.push_back({ EquipedArmorInfoArray + kArmorInfoLevel, &l2.armorLevel0, sizeof(uint8_t) });
            r2.push_back({ EquipedArmorInfoArray + kArmorInfoSize + kArmorInfoLevel, &l2.armorLevel1, sizeof(uint8_t) });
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
        ResolveArmorSlot(l2.armorType0, l2.armor0, l2.ArmorHP0, l2.armorLevel0);
        ResolveArmorSlot(l2.armorType1, l2.armor1, l2.ArmorHP1, l2.armorLevel1);

        // 按 EquipmentType 识别：Helmet=1 / BreastPlate=5；旧数据无类型时退回 0=甲、1=头。
        uint64_t bodyId = 0, helmetId = 0;
        float bodyHp = 0.0f, helmetHp = 0.0f;
        if (l2.armorType0 == 1) { helmetId = l2.armor0; helmetHp = l2.ArmorHP0; }
        else if (l2.armorType0 == 5) { bodyId = l2.armor0; bodyHp = l2.ArmorHP0; }
        if (l2.armorType1 == 1 && !helmetId) { helmetId = l2.armor1; helmetHp = l2.ArmorHP1; }
        else if (l2.armorType1 == 5 && !bodyId) { bodyId = l2.armor1; bodyHp = l2.ArmorHP1; }
        if (!bodyId && !helmetId) { bodyId = l2.armor0; bodyHp = l2.ArmorHP0; helmetId = l2.armor1; helmetHp = l2.ArmorHP1; }
        if (bodyHp <= 0.0f && l2.BodyArmorAttr > 0.0f) bodyHp = l2.BodyArmorAttr;
        if (helmetHp <= 0.0f && l2.HelmetArmorAttr > 0.0f) helmetHp = l2.HelmetArmorAttr;
        // Draw.cpp: 元素0=头、元素1=甲；ArmorInfo.ArmorLevel 兜底。
        // 名称注意：getArmorLevel() 实际映射 1101xx 头盔，getHelmetLevel() 实际映射 1105xx 护甲。
        int helmetLevel = getArmorLevel(helmetId);
        int bodyLevel = getHelmetLevel(bodyId);
        if (!helmetLevel) helmetLevel = (l2.armorType0 == 1 ? l2.armorLevel0 : (l2.armorType1 == 1 ? l2.armorLevel1 : 0));
        if (!bodyLevel) bodyLevel = (l2.armorType0 == 5 ? l2.armorLevel0 : (l2.armorType1 == 5 ? l2.armorLevel1 : 0));
        EquipTarryLevel[0] = helmetLevel;
        EquipTarryLevel[1] = bodyLevel;
        ArmorHP[0] = helmetHp;
        ArmorHP[1] = bodyHp;
    }
}

// [离散读] 跨角色分批更新：所有角色 L0 一次批读、L1 一次、L2 一次。
// 16 个角色时 IOCTL 从 16*3=48 降到 3（超过 256 条/4KB 时客户端自动再拆）。
void Character::UpdateBatch(std::vector<Character>& list)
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
        c.HealthComp = l0[i].HealthComp & 0xFFFFFFFFFFULL;
        c.APlayerState = l0[i].APlayerState & 0xFFFFFFFFFFULL;
        c.BlackBoard = l0[i].BlackBoard & 0xFFFFFFFFFFULL;
        c.USkeletalMeshComponent = l0[i].USkeletalMeshComponent & 0xFFFFFFFFFFULL;
        c.CharacterEquip = l0[i].CharacterEquip & 0xFFFFFFFFFFULL;
        c.CharacterMovement = l0[i].CharacterMovement & 0xFFFFFFFFFFULL;
        c.RootComponent = GameCoordinates::CurrentBuild() ? (l0[i].Root & 0xFFFFFFFFFFULL) : l0[i].Root;
        c.AICharacterTags = l0[i].AICharacterTags & 0xFFFFFFFFFFULL;
        c.bIsAI = !mem::IsValidPointer(c.APlayerState);
    }

    struct L1Fields {
        uintptr_t GPAttributeSetHealth, EquipedArmorInfoArray, PlayerNamePtr;
        int cotne;
        int EquipedArmorInfoArrayCount;
        bool bFinishGame;
        DWORD32 TeamId, camp;
        int HeroID;
        uint8_t AITags;
    };
    std::vector<L1Fields> l1(n);
    specs.clear();
    for (size_t i = 0; i < n; ++i) {
        auto& c = list[i];
        if (!c.Objaddr) continue;
        specs.push_back({ c.HealthComp + Off.GPAttributeSetHealth, &l1[i].GPAttributeSetHealth, sizeof(uintptr_t) });
        specs.push_back({ c.CharacterEquip + Off.EquipedArmorInfoArray, &l1[i].EquipedArmorInfoArray, sizeof(uintptr_t) });
        specs.push_back({ c.CharacterEquip + Off.EquipedArmorInfoArray + 0x8, &l1[i].EquipedArmorInfoArrayCount, sizeof(int) });
        specs.push_back({ c.USkeletalMeshComponent + Off.BoneArray + 0x8, &l1[i].cotne, sizeof(int) });
        if (!c.bIsAI) {
            specs.push_back({ c.APlayerState + Off.bFinishGame, &l1[i].bFinishGame, sizeof(bool) });
            specs.push_back({ c.APlayerState + Off.TeamId, &l1[i].TeamId, sizeof(DWORD32) });
            specs.push_back({ c.APlayerState + Off.camp, &l1[i].camp, sizeof(DWORD32) });
            specs.push_back({ c.APlayerState + Off.HeroID, &l1[i].HeroID, sizeof(int) });
            specs.push_back({ c.APlayerState + Off.PlayerNamePrivate, &l1[i].PlayerNamePtr, sizeof(uintptr_t) });
        } else {
            specs.push_back({ c.AICharacterTags, &l1[i].AITags, sizeof(uint8_t) });
        }
    }
    mem::ReadBatch(specs.data(), specs.size());   // L1: 全部角色 1 批

    for (size_t i = 0; i < n; ++i) {
        auto& c = list[i];
        c.GPAttributeSetHealth = l1[i].GPAttributeSetHealth & 0xFFFFFFFFFFULL;
        c.EquipedArmorInfoArray = l1[i].EquipedArmorInfoArray & 0xFFFFFFFFFFULL;
        c.EquipedArmorInfoArray_Count = l1[i].EquipedArmorInfoArrayCount;
        c.cotne = l1[i].cotne;
        if (!c.bIsAI) {
            c.bFinishGame = l1[i].bFinishGame;
            if (c.bFinishGame) c.Objaddr = 0;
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
        float IsAlive, MaxHealth, ArmorHP0, ArmorHP1, BodyArmorAttr, HelmetArmorAttr;
        uint64_t armor0, armor1;
        uint8_t armorType0, armorType1, armorLevel0, armorLevel1;
        wchar_t name[18];
    };
    std::vector<L2Fields> l2(n);
    specs.clear();
    for (size_t i = 0; i < n; ++i) {
        auto& c = list[i];
        specs.push_back({ c.GPAttributeSetHealth + Off.IsAlive, &l2[i].IsAlive, sizeof(float) });
        if (!c.bIsAI && l1[i].PlayerNamePtr) specs.push_back({ l1[i].PlayerNamePtr, l2[i].name, sizeof(l2[i].name) });
        if (c.Objaddr) {
            specs.push_back({ c.GPAttributeSetHealth + Off.MaxHealth, &l2[i].MaxHealth, sizeof(float) });
            specs.push_back({ c.GPAttributeSetHealth + 0x68 + 0x08, &l2[i].BodyArmorAttr, sizeof(float) });
            specs.push_back({ c.GPAttributeSetHealth + 0x90 + 0x08, &l2[i].HelmetArmorAttr, sizeof(float) });
            if (c.EquipedArmorInfoArray) {
                specs.push_back({ c.EquipedArmorInfoArray + kArmorInfoType, &l2[i].armorType0, sizeof(uint8_t) });
                specs.push_back({ c.EquipedArmorInfoArray + kArmorInfoSize + kArmorInfoType, &l2[i].armorType1, sizeof(uint8_t) });
                specs.push_back({ c.EquipedArmorInfoArray + kArmorInfoItemID, &l2[i].armor0, sizeof(uint64_t) });
                specs.push_back({ c.EquipedArmorInfoArray + kArmorInfoSize + kArmorInfoItemID, &l2[i].armor1, sizeof(uint64_t) });
                specs.push_back({ c.EquipedArmorInfoArray + kArmorInfoArmorHP, &l2[i].ArmorHP0, sizeof(float) });
                specs.push_back({ c.EquipedArmorInfoArray + kArmorInfoSize + kArmorInfoArmorHP, &l2[i].ArmorHP1, sizeof(float) });
                specs.push_back({ c.EquipedArmorInfoArray + kArmorInfoLevel, &l2[i].armorLevel0, sizeof(uint8_t) });
                specs.push_back({ c.EquipedArmorInfoArray + kArmorInfoSize + kArmorInfoLevel, &l2[i].armorLevel1, sizeof(uint8_t) });
            }
        }
    }
    mem::ReadBatch(specs.data(), specs.size());   // L2: 全部角色 1 批

    for (size_t i = 0; i < n; ++i) {
        auto& c = list[i];
        c.IsAlive = l2[i].IsAlive;
        if (c.IsAlive == 2) c.Objaddr = 0;
        if (!c.bIsAI) {
            if (l2[i].name[0]) c.PlayerNamePrivate = WstringToUTF8(l2[i].name);
            else c.PlayerNamePrivate.clear();
        }
        if (c.Objaddr) {
            c.MaxHealth = l2[i].MaxHealth;
            ResolveArmorSlot(l2[i].armorType0, l2[i].armor0, l2[i].ArmorHP0, l2[i].armorLevel0);
            ResolveArmorSlot(l2[i].armorType1, l2[i].armor1, l2[i].ArmorHP1, l2[i].armorLevel1);

            // 按 EquipmentType 识别：Helmet=1 / BreastPlate=5；旧数据无类型时退回 0=甲、1=头。
            uint64_t bodyId = 0, helmetId = 0;
            float bodyHp = 0.0f, helmetHp = 0.0f;
            if (l2[i].armorType0 == 1) { helmetId = l2[i].armor0; helmetHp = l2[i].ArmorHP0; }
            else if (l2[i].armorType0 == 5) { bodyId = l2[i].armor0; bodyHp = l2[i].ArmorHP0; }
            if (l2[i].armorType1 == 1 && !helmetId) { helmetId = l2[i].armor1; helmetHp = l2[i].ArmorHP1; }
            else if (l2[i].armorType1 == 5 && !bodyId) { bodyId = l2[i].armor1; bodyHp = l2[i].ArmorHP1; }
            if (!bodyId && !helmetId) { bodyId = l2[i].armor0; bodyHp = l2[i].ArmorHP0; helmetId = l2[i].armor1; helmetHp = l2[i].ArmorHP1; }
            if (bodyHp <= 0.0f && l2[i].BodyArmorAttr > 0.0f) bodyHp = l2[i].BodyArmorAttr;
            if (helmetHp <= 0.0f && l2[i].HelmetArmorAttr > 0.0f) helmetHp = l2[i].HelmetArmorAttr;
            // Draw.cpp: 元素0=头、元素1=甲；ArmorInfo.ArmorLevel 兜底。
            // 名称注意：getArmorLevel() 实际映射 1101xx 头盔，getHelmetLevel() 实际映射 1105xx 护甲。
            int helmetLevel = getArmorLevel(helmetId);
            int bodyLevel = getHelmetLevel(bodyId);
            if (!helmetLevel) helmetLevel = (l2[i].armorType0 == 1 ? l2[i].armorLevel0 : (l2[i].armorType1 == 1 ? l2[i].armorLevel1 : 0));
            if (!bodyLevel) bodyLevel = (l2[i].armorType0 == 5 ? l2[i].armorLevel0 : (l2[i].armorType1 == 5 ? l2[i].armorLevel1 : 0));
            c.EquipTarryLevel[0] = helmetLevel;
            c.EquipTarryLevel[1] = bodyLevel;
            c.ArmorHP[0] = helmetHp;
            c.ArmorHP[1] = bodyHp;
        }
    }


}



void Character::Scatter_Prepare(VMMDLL_SCATTER_HANDLE Handle)
{
    mem::scatterPrep(Handle, USkeletalMeshComponent + Off.FActor, sizeof(FTransform));

    if (!bIsAI) {
        mem::scatterPrep(Handle, RootComponent + Off.RelativeRotation + 0x4, sizeof(float));//Yaw
    }
    mem::scatterPrep(Handle, GPAttributeSetHealth + Off.Health, sizeof(float));//curhp

    if (!BisMyTeam)
    {
        mem::scatterPrep(Handle, CharacterMovement + Off.Velocity, sizeof(FVector));//Velocity
        mem::scatterPrep(Handle, GPAttributeSetHealth + Off.ImpendingDeathHealth, sizeof(float));//DeathHealth
        mem::scatterPrep(Handle, GPAttributeSetHealth + Off.IsAlive, sizeof(float));//IsAlive
        mem::scatterPrep(Handle, USkeletalMeshComponent + Off.BoneArray, sizeof(uintptr_t));//骨骼数组
        mem::scatterPrep(Handle, USkeletalMeshComponent + Off.BoneArray + 0x10, sizeof(uintptr_t));

        mem::scatterPrep(Handle, USkeletalMeshComponent + Off.LastRenderTimeOnScreen, sizeof(float));
        mem::scatterPrep(Handle, USkeletalMeshComponent + Off.LastSubmitTime, sizeof(float));
        if (!bIsAI)
        {
            mem::scatterPrep(Handle, BlackBoard + Off.CurrentWeapon, sizeof(uintptr_t));
        }
    }
    
}

float Character::GetBulletSpeed() {
    uintptr_t UWeaponDataComponentFiring = mem::ReadEx<uintptr_t>(CurrentWeapon + Off.UWeaponDataComponentFiring) & 0xFFFFFFFFFFULL;
    uintptr_t UGPWeaponFireRecoilBase = mem::ReadEx<uintptr_t>(UWeaponDataComponentFiring + Off.UGPWeaponFireRecoilBase) & 0xFFFFFFFFFFULL;
    uintptr_t UGPWeaponFuncComponentFiring = mem::ReadEx<uintptr_t>(UGPWeaponFireRecoilBase + Off.UGPWeaponFuncComponentFiring) & 0xFFFFFFFFFFULL;
    uintptr_t UGPWeaponFireModeBase = mem::ReadEx<uintptr_t>(UGPWeaponFuncComponentFiring + Off.UGPWeaponFireModeBase) & 0xFFFFFFFFFFULL;
    uintptr_t UGPWeaponFireModeParamsBase = mem::ReadEx<uintptr_t>(UGPWeaponFireModeBase + Off.UGPWeaponFireModeParamsBase) & 0xFFFFFFFFFFULL;

    uintptr_t tempaddr = mem::ReadEx<uintptr_t>(CurrentWeapon + Off.FiringAnimOff);

    if (mem::IsValidPointer(tempaddr))
    {
        int tempacon = mem::ReadEx<int>(CurrentWeapon + Off.FiringAnimOff + 0x8);
        if (tempacon > 0 && tempacon < 300)
        {
            for (int i = 0; i < tempacon; i++)
            {
                uint64_t add = mem::ReadEx<uintptr_t>(tempaddr + i * 0x10);
                int id = mem::ReadEx<int>(add + Off.FName);
                if (GetFname(id) == "WeaponFuncComponentFiringAnim")
                {
                    FireRecoil = add + Off.FireRecoil;
                    //printf("%p\n", FireRecoil);
                }
            }
        }
    }
    return mem::ReadEx<float>(UGPWeaponFireModeParamsBase + Off.BulletBaseParam);
}

bool Character::Bone_Prepare(VMMDLL_SCATTER_HANDLE Handle) {
    bool prepared = false;
    if (!bIsAI && !BisMyTeam)
    {
        mem::scatterPrep(Handle, CurrentWeapon + Off.WeaponID, sizeof(uint64_t));//武器id
        mem::scatterPrep(Handle, CurrentWeapon + Off.WeaponPartNodes, sizeof(uintptr_t));//武器部件链表(首元素ItemID=武器ID)
        mem::scatterPrep(Handle, CurrentWeapon + Off.CurrentModularWeaponDesc, sizeof(uintptr_t));//武器描述
    }

    if (!BisMyTeam)
    {
        // [离散读] 只离散准备实际用到的 19 根骨骼（19 × 0x30 = 912 字节/角色），
        // 不再整块读 0xC30=3120 字节，骨骼带宽省约 70%；Bone_Read 仍按地址逐根读取。
        if (mem::IsValidPointer(BoneArray)) {
            for (size_t i = 0; i < BoneID.size() && i < 19; i++)
                mem::scatterPrep(Handle, BoneArray + BoneID[i] * 0x30, sizeof(FTransform));
            prepared = true;
        }
    }
    return prepared;
}


FVector Character::GetVelocity(FVector Pos, FVector Location, FLOAT BulletSpeed) {
    FLOAT FlyTime = Pos.Distance(Location) / BulletSpeed;
    FVector Vel = {
        Pos.X + Velocity.X * FlyTime,
        Pos.Y + Velocity.Y * FlyTime,
        Pos.Z + (Velocity.Z * FlyTime) + (230.f * FlyTime * FlyTime)
    };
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
    FDFMCommonItemRow = mem::ReadEx<uintptr_t>(Objaddr + Off.FDFMCommonItemRow);//struct AInventoryPickup : APickupBase  char pad_CF*[0x10];
    GameCoordinates::ReadActor(Objaddr, RelativeLocation);
}

void Pickup::UpItemRow(uint64_t FDFMCommonItemRow)
{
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
    GameCoordinates::ReadActor(Objaddr, RelativeLocation);
}

void Character::Scatter_Read(VMMDLL_SCATTER_HANDLE Handle)
{
    DWORD bytesRead = 0;
    if (SkipDecode) {
        // LOD: 沿用 Read.cpp 预置的缓存坐标，跳过加密解码（省大量单地址 IOCTL）
        if (bIsAI) {
            // [只解玩家] AI 坐标是明文 C2W：从已打包的数据批里直接取（零额外 IOCTL）
            mem::scatterRead(Handle, USkeletalMeshComponent + Off.FActor, sizeof(FTransform), (PBYTE)&FActor, &bytesRead);
            mem::scatterRead(Handle, GPAttributeSetHealth + Off.Health, sizeof(FLOAT), (PBYTE)&CurHealth, &bytesRead);
            if (!BisMyTeam) {
                mem::scatterRead(Handle, GPAttributeSetHealth + Off.ImpendingDeathHealth, sizeof(FLOAT), (PBYTE)&DeathHealth, &bytesRead);
                mem::scatterRead(Handle, GPAttributeSetHealth + Off.IsAlive, sizeof(FLOAT), (PBYTE)&IsAlive, &bytesRead);
            }
        }
        if (!BisMyTeam) {
            // [骨骼修复] LOD/AI 分支之前直接 return，BoneArray 保持 Character 构造时的未初始化值，
            // 导致对局里 AI/未解码玩家的 Bone_Prepare 用垃圾指针 → 骨骼坐标异常。
            // 这里从 Scatter_Prepare 已打包的数据批里取指针（零额外 IOCTL）。
            mem::scatterRead(Handle, USkeletalMeshComponent + Off.BoneArray, sizeof(uintptr_t), (PBYTE)&BoneArray, &bytesRead);
            mem::scatterRead(Handle, USkeletalMeshComponent + Off.BoneArray + 0x10, sizeof(uintptr_t), (PBYTE)&BoneArrayB, &bytesRead);
            BoneArray = BoneArray != 0 ? BoneArray : BoneArrayB;
            BoneArray &= 0xFFFFFFFFFFULL;
        }
        PositionValid = std::isfinite(FActor.Translation.X) && std::isfinite(FActor.Translation.Y) && std::isfinite(FActor.Translation.Z) &&
            (FActor.Translation.X != 0 || FActor.Translation.Y != 0 || FActor.Translation.Z != 0);
        if (PositionValid) RelativeLocation = FActor.Translation;
        // [血量抗闪] LOD 帧不读血量，从持久缓存恢复，避免血条空闪
        if (Objaddr) {
            auto _ih=g_healthCache.find(Objaddr); if(_ih!=g_healthCache.end()) CurHealth=_ih->second;
            auto _ia=g_aliveCache.find(Objaddr);  if(_ia!=g_aliveCache.end()) IsAlive=_ia->second;
            auto _id=g_deathCache.find(Objaddr);  if(_id!=g_deathCache.end()) DeathHealth=_id->second;
        }
        return;
    }
    mem::scatterRead(Handle, USkeletalMeshComponent + Off.FActor, sizeof(FTransform), (PBYTE)&FActor, &bytesRead);
    PositionValid = bytesRead == sizeof(FTransform);
    if (GameCoordinates::CurrentBuild()) {
        // Decode the mesh's own world translation. Substituting the capsule
        // root position here would shift the complete skeleton vertically.
        FVector position;
        // Remote players are simulated proxies: TenProtect zeroes the visible
        // RelativeLocation (X,Y only). The server-replicated world position
        // lives at actor+0x1CD4 (ReplicatedMovement.Location). Fall back to
        // it whenever the decoded/plain transform comes back as (0,0).
        constexpr uintptr_t kRemoteLoc = 0x1CD4ULL;
        // [跳过解密] C2W 平移本身有限且非零时直接使用（与 LOD 帧同一判据）；只有被 TenProtect 清零的远端玩家才走解密
        bool c2wSane = std::isfinite(FActor.Translation.X) && std::isfinite(FActor.Translation.Y) && std::isfinite(FActor.Translation.Z) &&
            fabsf(FActor.Translation.X) < 1.0e6f && fabsf(FActor.Translation.Y) < 1.0e6f && fabsf(FActor.Translation.Z) < 5.0e5f &&
            (fabsf(FActor.Translation.X) > 1.f || fabsf(FActor.Translation.Y) > 1.f);
        bool meshOk = false;
        if (c2wSane) { position = FActor.Translation; meshOk = true; }
        else meshOk = PositionValid && GameCoordinates::ReadComponent(USkeletalMeshComponent, position); if (!meshOk && RootComponent) { FVector rp2; if (GameCoordinates::ReadComponent(RootComponent, rp2)) { position = rp2; meshOk = true; } } if (!meshOk) { position = FActor.Translation; } bool posInvalid = !std::isfinite(position.X) || !std::isfinite(position.Y) || !std::isfinite(position.Z) || fabsf(position.X) > 1.0e6f || fabsf(position.Y) > 1.0e6f || (fabsf(position.X) < 1.f && fabsf(position.Y) < 1.f); if (posInvalid && Objaddr) { uintptr_t rpA = Objaddr + kRemoteLoc; float rx = mem::ReadEx<float>(rpA), ry = mem::ReadEx<float>(rpA + 4), rz = mem::ReadEx<float>(rpA + 8); if (std::isfinite(rx) && std::isfinite(ry) && std::isfinite(rz) && (fabsf(rx) > 1.f || fabsf(ry) > 1.f) && fabsf(rx) < 200000.f && fabsf(ry) < 200000.f && fabsf(rz) < 50000.f) { position = FVector(rx, ry, rz); meshOk = true; } } PositionValid = meshOk || (std::isfinite(position.X) && std::isfinite(position.Y) && std::isfinite(position.Z) && fabsf(position.X) < 1.0e6f && fabsf(position.Y) < 1.0e6f && (position.X != 0.f || position.Y != 0.f || position.Z != 0.f));
        if (PositionValid) FActor.Translation = position;
    }
    PositionValid = PositionValid && std::isfinite(FActor.Translation.X) &&
        std::isfinite(FActor.Translation.Y) && std::isfinite(FActor.Translation.Z) &&
        (FActor.Translation.X != 0 || FActor.Translation.Y != 0 || FActor.Translation.Z != 0);
    if (PositionValid) RelativeLocation = FActor.Translation;

    if (!bIsAI) {
        mem::scatterRead(Handle, RootComponent + Off.RelativeRotation + 0x4, sizeof(float), (PBYTE)&RotationYaw, &bytesRead);
    }
    mem::scatterRead(Handle, GPAttributeSetHealth + Off.Health, sizeof(FLOAT), (PBYTE)&CurHealth, &bytesRead);

    if (!BisMyTeam)
    {
        mem::scatterRead(Handle, CharacterMovement + Off.Velocity, sizeof(FVector), (PBYTE)&Velocity, &bytesRead);
        mem::scatterRead(Handle, GPAttributeSetHealth + Off.ImpendingDeathHealth, sizeof(FLOAT), (PBYTE)&DeathHealth, &bytesRead);
        mem::scatterRead(Handle, GPAttributeSetHealth + Off.IsAlive, sizeof(FLOAT), (PBYTE)&IsAlive, &bytesRead);

        mem::scatterRead(Handle, USkeletalMeshComponent + Off.BoneArray, sizeof(uintptr_t), (PBYTE)&BoneArray, &bytesRead);
        mem::scatterRead(Handle, USkeletalMeshComponent + Off.BoneArray + 0x10, sizeof(uintptr_t), (PBYTE)&BoneArrayB, &bytesRead);
        mem::scatterRead(Handle, USkeletalMeshComponent + Off.LastRenderTimeOnScreen, sizeof(float), (PBYTE)&LastRenderTimeOnScreen, &bytesRead);
        mem::scatterRead(Handle, USkeletalMeshComponent + Off.LastSubmitTime, sizeof(float), (PBYTE)&LastSubmitTime, &bytesRead);
        if (!bIsAI)
        {
            mem::scatterRead(Handle, BlackBoard + Off.CurrentWeapon, sizeof(uintptr_t), (PBYTE)&CurrentWeapon, &bytesRead);
            CurrentWeapon &= 0xFFFFFFFFFFULL;
        }
        BoneArray = BoneArray != 0 ? BoneArray : BoneArrayB;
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
        // [血量抗闪] 合法则写入持久缓存；非法(非有限/负/0但未死)则回退上次有效值。
        {
            bool _hpBad = !std::isfinite(CurHealth) || CurHealth < 0.f || (CurHealth == 0.f && IsAlive != 2.f);
            if (!_hpBad) {
                if (Objaddr) g_healthCache[Objaddr] = CurHealth;
                if (Objaddr) g_aliveCache[Objaddr] = IsAlive;
                if (Objaddr && std::isfinite(DeathHealth)) g_deathCache[Objaddr] = DeathHealth;
            } else {
                auto _hit=g_healthCache.find(Objaddr);
                if(_hit!=g_healthCache.end()) CurHealth=_hit->second;
                else if(MaxHealth>0.f) CurHealth=MaxHealth;
            }
        }
        }
    }
    //这里开始每个对象的二次分散设置
}

void Character::Bone_Read(VMMDLL_SCATTER_HANDLE Handle) {
    DWORD bytesRead = 0;

    if (!bIsAI && !BisMyTeam)
    {
        mem::scatterRead(Handle, CurrentWeapon + Off.WeaponID, sizeof(uint64_t), (PBYTE)&WeaponID, &bytesRead);
        mem::scatterRead(Handle, CurrentWeapon + Off.WeaponPartNodes, sizeof(uintptr_t), (PBYTE)&WeaponPartNodes, &bytesRead);
        mem::scatterRead(Handle, CurrentWeapon + Off.CurrentModularWeaponDesc, sizeof(uintptr_t), (PBYTE)&CurrentWeaponDesc, &bytesRead);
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
            // [骨骼读取校验] 离散读取的 19 根骨骼；读失败/非有限值/塌到世界原点 → 回退该骨点上一帧有效值，杜绝垃圾骨骼=闪。
            static std::unordered_map<uint64_t, std::array<FVector,19>> g_boneHist;
            static std::unordered_map<uint64_t, std::array<bool,19>>    g_boneHistOk;
            std::array<FVector,19> _cur; std::array<bool,19> _curOk{};
            auto _hit = g_boneHist.find(Objaddr);
            for (size_t i = 0; i < BoneID.size() && i < 19; i++)
            {
                FTransform bone; DWORD _br = 0;
                mem::scatterRead(Handle, BoneArray + BoneID[i] * 0x30, sizeof(FTransform), (PBYTE)&bone, &_br);
                bool ok = (_br == sizeof(FTransform))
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
