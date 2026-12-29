#pragma once
#include "DeadBodyType.h"
#include "../Memory/Mem.h"
#include "../Imguibase/imguibase.h"
#include "../Function/Function.h"
#include "../Game/SceneClassifier.h"
#include"../struct.h"
#include <atomic>
#include <mutex>
#include <unordered_set>
#include <shared_mutex>
extern Offset Off;
extern 菜单开关 开关;
extern std::mutex DataA;
extern std::mutex DataAA;
extern std::mutex DataB;
extern std::shared_mutex DrawA;
extern std::shared_mutex DrawB;
extern std::shared_mutex DrawC;
extern std::shared_mutex GameLock;   // protects GData::Game
extern std::shared_mutex PlayerLock; // protects GData::LPlayere / LastWeapon* / LastBulletSpeed
extern std::shared_mutex MapLock;    // protects Map:: map geometry (non-atomic fields)
extern std::atomic<bool> g_exitRequested; // worker-thread shutdown signal


bool CheckClassName(
    const std::string& ClassName,
    const std::vector<char>& requiredOrder,
    size_t maxOffset = 3 // 允许字符间隔的阈值（最大相距 maxOffset 个字符）
);

// 最近一次经过确认的稳定场景；UpMode 与坐标密钥策略共用这一份发布结果。
scene_classifier::SceneSnapshot CurrentStableGameScene();
bool GameSceneAllowsPositionKeyAcquisition();

// 当前地图与世界级对象的地址集合，由 GetData 刷新，供后续分散读取复用。
class GameData {
public:
    uint64_t Uworld = 0;
    uint64_t ADFMGameState = 0;
    uint32_t MapConfig = 0;
    uint64_t ULevel = 0;
    uint64_t WorldArray = 0;
    DWORD32 WorldArray_Count = 0;
    uint64_t NetDriver = 0;
    uint64_t NetDriverArray = 0;
    DWORD32 NetDriverArray_Count = 0;
    uint64_t ULevels = 0;
    int ULevelsCount = 0;
    GameData();
    void UpdateData(uint64_t Base);
};

// 发现阶段得到的通用 Actor 条目；具体角色、物资、死亡盒等对象由派生类补充属性。
class GActor
{
public:
    uint64_t Objaddr;
    std::string ClassName;
    int ID;
    // 发现阶段分类：1=角色，2=拾取物，3=密码锁，4=可容器，5=死亡盒，6=调试，7=撤离相关。
    int Type;

    void Scatter_Prepare(VMMDLL_SCATTER_HANDLE Handle);
    void Scatter_Read(VMMDLL_SCATTER_HANDLE Handle);


    GActor() : Objaddr(0), ClassName("") {}
    //GActor(uint64_t Addr, int ID);

    GActor(uint64_t Addr, int ID) {
        {
            this->Objaddr = Addr;
            this->ID = ID;
        }
    }

    bool IsMan() {

        if (
            ClassName == "CharacterEquip"
            || ClassName == "CharacterFashionComponent"
            || ClassName == "DFMCharacterAmbientAudioFSM"
            || ClassName == "BP_PropertyReplicationCharacterHealth_C_PropertyReplicationActor_UniqueName"
            || ClassName == "AICharacterSignificanceComponent"
            || ClassName == "SOLCharacterEquipComponent"
            || ClassName == "DFMCharacterBattleClass"
            || ClassName == "DFMCharacterFSM_Main_C"
            || ClassName == "BP_DFMCharacter_SafeHouse_C"
            || ClassName == "BP_CharacterLODSystem_C"
            || ClassName == "BP_HallCharacter_C"
            || ClassName == "BP_DFMCharacter_CS1P"
            || ClassName == "BP_HallCharacter"
            )
        {
            return false;
        }

        if (ClassName.find("Character") != ClassName.npos) return true;
        return false;
    }

    bool IsPickup() {
        if (ClassName.find("BP_InventoryPickup_C") != ClassName.npos) return true;
        return false;
    }

    bool IsPackBox() {
        if (CheckClassName(ClassName, { 'B', '_', 'n', 'e', 'a', 't' })) return true;
        return false;
    }

    bool IsCodedLock() {
        if (ClassName.find("BP_Interactor_CodedLock") != ClassName.npos) return true;
        if (ClassName.find("BP_Interact_PC_") != ClassName.npos) return true;
        if (ClassName.find("BP_Interact_Computer") != ClassName.npos) return true;
        if (CheckClassName(ClassName, { 'B', '_', 'n', 'e', 'a', 't', 'C', 'm', 'u', 'e' })) return true;
        return false;
    }

    bool IsExit() {
        if (ClassName.find("PlayerExit") != ClassName.npos) return true;
        if (ClassName.find("ExitTrigger") != ClassName.npos) return true;
        if (ClassName.find("EvacArea") != ClassName.npos) return true;
        return false;
    }

    bool IsDeadBox() {
        if (ClassName.find("DeadBody") != ClassName.npos) return true;
        if (ClassName.find("DeadBox") != ClassName.npos) return true;
        if (ClassName.find("Corpse") != ClassName.npos) return true;
        return false;
    }

    bool IsAActor() {
        if (Objaddr == 0)  return false;
        Type = 0;
        if (IsMan()) Type = 1;

        if (IsPickup()) Type = 2;

        if (开关.密码显示)
        {
            if (IsCodedLock())Type = 3;
        }

        if (开关.拉闸点显示 || 开关.撤离点显示)
        {
            if (IsExit())Type = 7;
        }

        // 死亡盒类名可能同时包含 InventoryPickup，因此必须先判定死亡盒，
        // 再判定普通背包盒，避免被较宽泛的盒类规则提前归类。
        if (Type == 0 && IsDeadBox())
        {
            Type = 5;
        }

        if (Type == 0 && IsPackBox())
        {
            Type = 4;
        }

        if (开关.调试模式 && Type == 0)
        {
            //printf("%s\n",ClassName.c_str());
            Type = 6;
        }

        return (Type > 0) ? true : false;
    }
};

extern std::vector<GActor> AFPrt;
extern std::vector <uint64_t>PackBoxlevel;
extern std::vector<uintptr_t> ValidArrayAddrs;
extern std::vector<int> ValidArrayCounts;

struct CharacterDecodeTask {
    // 单个角色的坐标解密任务：由主读取线程准备，协作调度器在 Fiber 上执行。
    bool needDecode = false;
    std::uint64_t meshComponent = 0;
    std::uint64_t rootComponent = 0;
    std::uint64_t actor = 0;
    bool bIsAI = false;
};

struct CharacterDecodeResult {
    // 解码任务只返回候选坐标与来源信息；最终写入 Character 仍由调用线程完成。
    bool ran = false;
    bool resolved = false;
    bool haveMeshZ = false;
    bool triedReplicated = false;
    float meshZ = 0.f;
    FVector position{};
};

// 骨骼/武器一轮批读的结果：由 ATK 链式波次填充，再由 Character 应用。
struct BoneWeaponReadResult {
    bool loaded = false;
    bool weaponIDLoaded = false;
    std::uint64_t weaponID = 0;
    bool partNodesLoaded = false;
    std::uint64_t weaponPartNodes = 0;
    bool weaponDescLoaded = false;
    std::uint64_t currentWeaponDesc = 0;
    bool nodeLoaded = false;
    std::uint64_t nodeWeaponID = 0;
    bool descLoaded = false;
    std::uint64_t descWeaponID = 0;
};

// 在单个调度线程上协作式解码多个角色；各角色的读取在批次边界合并提交，
// 调用线程负责把结果统一写回 Character。
void DecodeCharacterPositions(const std::vector<CharacterDecodeTask>& tasks,
                              std::vector<CharacterDecodeResult>& results);

// 角色领域对象：保存从 Actor 发现到属性、骨骼和坐标解析后的当前帧快照。
// 该对象不属于统一 Observation 数据面，而是旧 GData 过渡链路中的可变工作副本。
class Character : public GActor
{
public:



    std::vector<int> BoneID = {
      32,//头
      30,//锁骨
      4,//胸口
      3,//腹部
      1,//裆

      6,//右肩膀
      7,//右手肘
      8,//右手腱子
      10,//右手腕

      34,//左肩膀
      35,//左手肘
      36,//左腱子
      38,//左手掌

      62,//右屁股
      63,//右膝盖
      64,//右脚跟

      58,//左屁股
      59,//左膝盖
      60,//左脚跟
    };

    FVector BonePos[19]{};
    FTransform BoneTransform[19];
    bool BoneIsVisible[19];
    uint64_t RootComponent = 0;
    bool PositionValid = false;
    FVector RelativeLocation;
    FVector ComponentVelocity;
    // [骨骼抗闪] 对骨骼基准(ComponentToWorld)的四元数做帧间 Slerp 低通，抑制 C2W 四元数逐帧抖动(实测55%帧>2°)
    // 导致的整副骨骼旋转晃动=闪烁。平移(Translation)保持真实不做平滑。
    float SmoothQuat[4] = {0.f,0.f,0.f,1.f};
    bool HasSmoothQuat = false;
    float RotationYaw = 0.f;
    bool bisMy = false;
    uint64_t APlayerState;
    bool bIsAI = false;
    bool bFinishGame = false;
    bool bIsPlayerAI = false;   // GPPlayerState::bIsPlayerAI; bot players must be dropped
    DWORD32 camp;
    DWORD32 TeamId = 0;
    bool BisMyTeam = false;
    uint64_t HeroID;
    std::string PlayerNamePrivate;
    uint64_t CachedAttributeSetFireMode;
    uint64_t CachedAttributeSetWeaponAmmo;
    uint64_t FireRecoil;
    FRotator Recoil;
    uint64_t USkeletalMeshComponent;
    int cotne = 0;
    uint64_t CharacterMovement;
    FVector Velocity;
    uint64_t BoneArray = 0;
    uint64_t BoneArrayB = 0;
    FTransform FActor;
    float LastRenderTimeOnScreen;
    float LastSubmitTime;
    uint64_t PlayerController;
    uint64_t HealthComp;
    uint64_t GPAttributeSetHealth;
    uint64_t ImpendingDeathHealth;
    float CurHealth;
    float MaxHealth;
    float DeathHealth;
    float IsAlive;
    bool bIsVisual = false;
    bool SkipDecode = false;   // LOD: 本帧跳过加密坐标解密，沿用缓存坐标
    uint64_t BlackBoard;

    uint64_t Controller;

    uint64_t CharacterEquip;
    uint64_t EquipedArmorInfoArray = 0;
    DWORD32 EquipedArmorInfoArray_Count = 0;
    int EquipTarryType[2] = {};
    int EquipTarryLevel[2] = {};
    float ArmorHP[2] = {};

    uint64_t AICharacterTags;
    uint8_t AITags;

    int Dis;
    uint64_t CurrentWeapon;
    uint64_t CurrentWeaponDesc;
    uint64_t WeaponPartNodes;
    uint64_t WeaponID;
    uint64_t WeaponGUID;
    int WeaponType;
    float FOV;
    bool bIsZooming;
    bool bIsFiring;
    uint64_t LastOwnerUin;
    float WeaponAmmoCount;
    float FiringMode;
    void Update();
    // [离散读] 跨角色分批更新。deadOut 非空时，死亡角色在清空 Objaddr 前
    // 单独收集到 deadOut，供 F1 阵亡列表使用，不混入实时角色列表。
    static void UpdateBatch(std::vector<Character>& list,
                            std::vector<Character>* deadOut = nullptr);

    // 按武器描述估算弹速，供 AimBot 的前置量与弹道预测使用。
    float GetBulletSpeed();
    // 在主读取线程准备解密输入，坐标解码由单线程 Fiber 协作调度完成。
    CharacterDecodeTask PreparePositionDecode(VMMDLL_SCATTER_HANDLE Handle) const;
    // 两阶段分散读取：Prepare 只登记请求，Read 在批量提交后解析结果。
    void Scatter_Prepare(VMMDLL_SCATTER_HANDLE Handle);
    void Scatter_Read(VMMDLL_SCATTER_HANDLE Handle, bool haveCachedSpatial = false,
                      const CharacterDecodeResult* predecoded = nullptr);
    // 骨骼数据同样走 Prepare/Read 两阶段，并优先复用整块读取结果。
    bool Bone_Prepare(VMMDLL_SCATTER_HANDLE Handle);
    void Bone_Read(VMMDLL_SCATTER_HANDLE Handle, FTransform* boneBlock,
                   std::uint8_t* weaponBlock, size_t weaponBlockBytes);
    // 应用已批量读回的武器字段（只做掩码/依赖选择，不发起同步读取）。
    void ApplyBoneWeaponResult(const BoneWeaponReadResult& result);
    // 解码已读回的整块骨骼数据；不发起任何内存读取。
    void DecodeBoneBlock(const std::uint8_t* boneBlock, size_t boneBlockBytes);
    Character() : HeroID(0) {}
    Character(uint64_t Addr, std::string Fname) {
        {
            this->Objaddr = Addr;
            this->ClassName = Fname;
        }
    }
    FVector GetVelocity(FVector Pos, FVector Location, float BulletSpeed);

private:
    void GetPlayerName();
    std::string GetAIName(uint8_t id);
};

// 对选中的角色执行骨骼/武器 ATK 两阶段链式批读。
// 返回 true 表示 ATK 路径已处理（含部分项失败）；返回 false 表示传输失败，
// 调用方应回退到既有 VMM scatter 路径。
bool ReadCharacterBonesAtk(std::vector<Character>& characters,
                           const std::vector<size_t>& selected,
                           std::vector<char>* boneReadMask);

// 拾取物/物资的领域快照，包含行表解析后的名称、品质、尺寸和价值。
class Pickup : public GActor
{
public:
    FVector RelativeLocation;
    uint64_t FDFMCommonItemRow;
    std::string Name;
    ID3D11ShaderResourceView* Image = NULL;
    std::string ItemID;
    int32_t GameItemType = 0;//类型
    int32_t Quality = 0; //品质
    uint32_t ItemCount = 0;
    int32_t Length = 0; // 长
    int32_t Width = 0; // 宽
    int32_t InitialGuidePrice = 0; // 价值
    float Price = 0.0f;//转换单位后的价值;
    Pickup(uint64_t Addr) {
        {
            this->Objaddr = Addr;
        }
    }
    Pickup() : FDFMCommonItemRow(0) {}
    void UpPickupData();//在缓存中 更新物品数据
    void UpItemRow(uint64_t FDFMCommonItemRow, uint64_t inventoryItemInfo = 0);
    void UpItemRow2(uint64_t FDFMCommonItemRow);
};

// 对一批地面物资地址执行跨物资分波次读取：row 指针、协作坐标解码、
// 身份/校验元数据与 XOR 回退。输出字段语义与逐项 UpPickupData+UpItemRow
// 保持一致；身份校验失败或对象地址无效时输出的 Objaddr 会被清零。
void ReadGroundPickupsBatched(const std::vector<uint64_t>& addresses,
                              std::vector<Pickup>& out);

// 可搜索容器或死亡盒：自身是一个 Box，并持有内部物品列表及开启状态。
class Box : public Pickup
{
public:
    dead_body::Kind DeadBodyKind = dead_body::Kind::Unknown;
    std::vector<Pickup> Items;
    std::string Name;
    FVector RelativeLocation{};
    bool bHasOpened = false;
    uint64_t CurrentLootingPlayers = 0;
    uint32_t boxId = 0;
    uint64_t RepItemArray = 0;
    int RepItemCount = 0;
    ImColor Color{};
    Box() = default;
    void UpBoxData();
    Box(uint64_t Addr) {
        {
            this->Objaddr = Addr;
        }
    }
};

// 密码锁交互对象的轻量快照，密钥位数用于界面补零显示。
class CodedLock : public GActor
{
public:
    FVector RelativeLocation{};
    CodedLock() = default;
    CodedLock(uint64_t Addr) {
        {
            this->Objaddr = Addr;
        }
    }
    uint32_t PwdSum = 0;
    uint32_t Digits = 0;   // Interactor_CodedLock::PwdDigitsNum，用于补零显示

};

// 撤离点/触发区域对象；Active 状态来自当前局内交互字段。
class Exit : public GActor
{
public:
    FVector RelativeLocation{};
    Exit() = default;
    Exit(uint64_t Addr) {
        {
            this->Objaddr = Addr;
        }
    }
    std::string Name;
    bool bIsTriggerActive = false;
};

namespace GData
{
    // 旧采集链路的共享快照集合。地址字段多为原子值，复杂容器由 Update.cpp
    // 中声明的锁保护；新消费者应优先迁移到统一 ObservationView。
    extern std::vector<GActor> AActor;
    extern std::vector<Character> ACharacter;
    extern std::vector<Character> ADeadCharacter;
    extern std::vector<Character> DrawACharacter;
    extern std::vector<Character> DrawTacticalDead;
    extern std::vector<Box> DrawABox;
    extern std::vector<Box> DrawADBox;
    extern std::vector<Pickup> APickup;
    extern std::vector<Pickup> ADbug;
    extern std::vector<Box> ABox;
    extern std::vector<Box> ADBox;
    extern std::vector<CodedLock> ACodedLock;
    extern std::vector<Exit> AExit;
    extern GameData Game;
    extern uint64_t LastWeaponID;
    extern uint64_t LastWeaponGUID;
    extern FLOAT LastBulletSpeed;
    extern uint64_t PlayerController;
    extern std::atomic<uint64_t> APawn;
    extern Character LPlayere;
    extern std::atomic<uint64_t> FCameraCacheEntry;
    extern std::atomic<uint64_t> MatrixPrt;
}
