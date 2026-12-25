#pragma once
#include "DeadBodyType.h"
#include "../Memory/Mem.h"
#include "../Imguibase/imguibase.h"
#include "../Function/Function.h"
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
extern std::shared_mutex CamLock;
extern std::shared_mutex GameLock;   // protects GData::Game
extern std::shared_mutex PlayerLock; // protects GData::LPlayere / LastWeapon* / LastBulletSpeed
extern std::shared_mutex MapLock;    // protects Map:: map geometry (non-atomic fields)
extern std::atomic<bool> g_exitRequested; // worker-thread shutdown signal


bool CheckClassName(
    const std::string& ClassName,
    const std::vector<char>& requiredOrder,
    size_t maxOffset = 3 // 允许字符间隔的阈值（最大相距 maxOffset 个字符）
);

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

class GActor
{
public:
    uint64_t Objaddr;
    std::string ClassName;
    int ID;
    int Type;//1是人，2是物品，3是盒子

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

        // ?????InventoryPickup_DeadBody????????????
        // ????????? IsPackBox ?????????? Type=4?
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
    bool needDecode = false;
    std::uint64_t meshComponent = 0;
    std::uint64_t rootComponent = 0;
    std::uint64_t actor = 0;
    bool bIsAI = false;
};

struct CharacterDecodeResult {
    bool ran = false;
    bool resolved = false;
    bool haveMeshZ = false;
    bool triedReplicated = false;
    float meshZ = 0.f;
    FVector position{};
};

// Four-worker persistent pool for per-player coordinate decryption. Each worker
// thread owns its thread_local decoder/block cache, so only independent players
// run concurrently; the caller applies results to Character on its own thread.
void DecodeCharacterPositions(const std::vector<CharacterDecodeTask>& tasks,
                              std::vector<CharacterDecodeResult>& results);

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

    float GetBulletSpeed();
    CharacterDecodeTask PrepareCoordinateDecode(VMMDLL_SCATTER_HANDLE Handle) const;
    void Scatter_Prepare(VMMDLL_SCATTER_HANDLE Handle);
    void Scatter_Read(VMMDLL_SCATTER_HANDLE Handle, bool haveCachedSpatial = false,
                      const CharacterDecodeResult* predecoded = nullptr);
    bool Bone_Prepare(VMMDLL_SCATTER_HANDLE Handle);
    void Bone_Read(VMMDLL_SCATTER_HANDLE Handle, FTransform* boneBlock = nullptr,
                   std::uint8_t* weaponBlock = nullptr, size_t weaponBlockBytes = 0);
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
    extern FMinimalViewInfo ACamera;
    extern std::atomic<uint64_t> MatrixPrt;
    extern FMatrix AMatrix;
}
