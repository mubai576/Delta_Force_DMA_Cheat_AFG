#pragma once
// 偏移量常量模块：集中维护 2026-12-17 CE 实测与 2026-12-19
// SDK/线上复核的字段偏移。 被
// coord_decoder/coord_shadow、actor_readers/loot_reader、live_mode 与 radar_map
// 引用； 修改任何常量前须先记录 docs/1203 下的实测依据与回滚方案。
#include <cstdint>

// DeltaForceClient-Win64-Shipping.exe offsets verified from the 2026-12-17 CE
// live capture.
namespace coord_current {
using Address = std::uint64_t;

constexpr Address ImageBase = 0x140000000ULL;
constexpr Address WorldRva = 0x1E122428ULL;
constexpr Address DispatcherRva = 0x3187F60ULL;
constexpr Address Bank6EntryRva = 0x3188100ULL;
constexpr Address BankBaseRva = 0x1E779C40ULL;
constexpr Address BankStride = 0x2C0ULL;
constexpr Address TlsIndexRva = 0x1EF890D8ULL;
constexpr Address BackendGlobalRva = 0x1D5A7768ULL;
constexpr Address ExpectedBackendRva = 0x1E77B610ULL;
constexpr Address BackendCoreRva = 0x3187940ULL;
constexpr Address CallbackSlotRva = 0x1D5A7710ULL;
constexpr Address SnapshotAccessorSlotRva = 0x1DF53C80ULL;
constexpr Address SnapshotAccessorRva = 0xE07A60ULL;
constexpr Address TlsValueTableRva = 0x1D5A70C0ULL;

constexpr Address MetadataTablesOffset = 0x228ULL;
constexpr Address ContextPrimaryOffset = 0x258ULL;
constexpr Address ContextSecondaryOffset = 0x268ULL;
constexpr Address BankCallbackFlagOffset = 0x1F0ULL;
constexpr Address FrameGenerationOffset = 0x80ULL;
constexpr Address FrameBaseOffset = 0xC0ULL;
constexpr Address FrameStride = 0x40ULL;

constexpr Address WorldGameStateOffset = 0x140ULL;
constexpr Address WorldLevelsOffset = 0x158ULL;
// GameState -> PlayerArray（TArray：data 指针 + 8 字节处的 count）。
constexpr Address GameStatePlayerArrayOffset = 0x388ULL;
constexpr Address PlayerStatePawnOffset = 0x3F8ULL;
constexpr Address PlayerStateNameOffset = 0x478ULL;

// 玩家生命字段与受保护指针密钥（实测值，勿凭经验改动）。
// Pawn health fields (2026-12-19 live PID 16312): every live pawn reads 100/100
// here; neighbouring 0x20a8 changes continuously (not health).  Alive is
// derived as pawn present && health > 0.
constexpr Address PawnHealthOffset = 0x209CULL;
constexpr Address PawnMaxHealthOffset = 0x20A0ULL;

// Protected pointer fields (world+0x140 GameState, actor/pawn+0x180
// RootComponent) are intermittently stored as (random/tag high16 | (pointer40 ^
// key40)).  The same 40-bit XOR key was observed for GameState and every
// encrypted root pointer in PID 16312; callers still validate the decoded
// pointer and try the plaintext form first because the field briefly holds the
// unobfuscated pointer too.
constexpr Address ProtectedPointerXorKey = 0xFAB433E808ULL;

// 角色身份/装备/武器/生命链偏移；指针字段带 40 位 XOR 混淆，必须用结构校验。
// 2026-12-19 live re-verification (PID 16312, 1203 client) for the web radar:
// the 1206 SDK field offsets still line up for identity / equipment / weapon /
// health-component chains, but the pointer fields use the same 40-bit XOR
// obfuscation as GameState/RootComponent and must be validated structurally.
constexpr Address WorldGameInstanceOffset = 0x190ULL;
constexpr Address GameInstanceLocalPlayersOffset = 0x38ULL;
constexpr Address LocalPlayerControllerOffset = 0x30ULL;
constexpr Address PlayerControllerPawnOffset = 0x3F0ULL;
constexpr Address PlayerStateTeamIdOffset = 0x668ULL;
constexpr Address PlayerStateHeroIdOffset = 0xA90ULL;
constexpr Address PawnBlackboardOffset = 0x1058ULL;
constexpr Address PawnHealthComponentOffset = 0x10F8ULL;
constexpr Address PawnCharacterEquipOffset = 0x25B0ULL;
constexpr Address BlackboardCurrentWeaponOffset = 0x5A8ULL;
constexpr Address WeaponPartNodesOffset = 0x8F0ULL;
constexpr Address HealthComponentHealthSetOffset = 0x280ULL;
constexpr Address HealthSetHealthOffset = 0x38ULL;
constexpr Address HealthSetMaxHealthOffset = 0x50ULL;
constexpr Address HealthSetArmorOffset = 0x70ULL;
constexpr Address HealthSetHelmetOffset = 0x98ULL;
constexpr Address CharacterEquipArmorArrayOffset = 0x1E8ULL;
constexpr Address ArmorInfoTypeOffset = 0x00ULL;
constexpr Address ArmorInfoItemIdOffset = 0x08ULL;
constexpr Address ArmorInfoHpOffset = 0x18ULL;
constexpr Address ArmorInfoLevelOffset = 0x80ULL;
constexpr Address ArmorInfoStride = 0x88ULL;
constexpr Address RootComponentRotationOffset = 0x178ULL;
// GameState+0x5E0 carries the current map id (observed 2202 = 零号大坝);
// GameState+0x720 mirrors it in this build.
constexpr Address GameStateMapIdOffset = 0x5E0ULL;
constexpr Address GameStateMapIdMirrorOffset = 0x720ULL;

// 装备槽位（头盔/护甲/胸挂/背包）布局；等级编码在 item_id 的固定十进制位。
// 2026-12-19 SDK (sdk/Class.cpp) + live PID 16312 verification:
// equipment component (CharacterEquipComponent) carries EquipmentInfoArray at
// +0x1D8 (stride 0x30). Slots observed live: 1 helmet, 5 body armor,
// 7 chest rig, 8 backpack, 9 safe box.
constexpr Address CharacterEquipEquipmentArrayOffset = 0x1D8ULL;
constexpr Address EquipmentInfoStride = 0x30ULL;
constexpr Address EquipmentInfoItemIdOffset = 0x00ULL;
constexpr Address EquipmentInfoDurabilityOffset = 0x18ULL;
constexpr Address EquipmentInfoMaxDurabilityOffset = 0x1CULL;
constexpr Address ArmorInfoMaxHpOffset = 0x1CULL;
constexpr int EquipmentSlotHelmet = 1;
constexpr int EquipmentSlotBodyArmor = 5;
constexpr int EquipmentSlotChestRig = 7;
constexpr int EquipmentSlotBackpack = 8;

// 物资/容器扫描链：GameState -> InteractSystem -> CachedFilterPickups。
// Loot / container scan (live PID 16312):
// GameState+0x870 -> InteractSystem; InteractSystem+0x800 is the active
// pickup actor array (TArray<AActor*> data/count). Each pickup actor follows
// DFMGameplay.PickupBase / InventoryPickup / InventoryPickup_Container.
constexpr Address GameStateInteractSystemOffset = 0x870ULL;
constexpr Address InteractSystemCachedPickupsOffset = 0x800ULL;
constexpr Address PickupInventoryGidOffset = 0x10A8ULL;
constexpr Address PickupStackCountOffset = 0x10D0ULL;
constexpr Address PickupDurabilityOffset = 0x10D8ULL;
constexpr Address PickupItemInfoOffset = 0x1310ULL;
constexpr Address InventoryItemIdCategoryOffset = 0x10ULL;
constexpr Address InventoryItemIdSequenceOffset = 0x14ULL;
constexpr Address InventoryItemGidOffset = 0x28ULL;
constexpr Address InventoryItemCountOffset = 0x38ULL;
constexpr Address InventoryItemDurabilityOffset = 0x40ULL;
// DFMCommonItemRow* stored inside InventoryItemInfo (+0x6E8). For a ground
// pickup the InventoryItemInfo starts at PickupItemInfoOffset; for a container
// item entry it starts at the RepItemArray item base.
constexpr Address InventoryItemRowOffset = 0x6E8ULL;
constexpr Address PickupItemRowOffset =
    PickupItemInfoOffset + InventoryItemRowOffset;
constexpr Address ItemRowQualityOffset = 0x68ULL;
constexpr Address ItemRowInitialGuidePriceOffset = 0xDCULL;
// InventoryPickup_Container::RepItemArray (ItemArray, 0x120 bytes) embeds
// TArray<InventoryItemInfo> at +0x108 (data ptr + count/max) with stride 0x898.
constexpr Address ContainerRepItemArrayOffset = 0x2138ULL;
constexpr Address ContainerItemArrayItemsOffset = 0x108ULL;
constexpr Address ContainerItemStride = 0x898ULL;
constexpr Address ContainerItemCountOffset = 0x38ULL;
constexpr std::uint32_t ContainerMaxItems = 64u;
// GPPlayerState::KillInfoHitstorys (TArray, ptr + count/max) at +0x620.
constexpr Address PlayerStateKillHistoryOffset = 0x620ULL;
// GPPlayerState 64-bit Uin (observed live at +0x498; matches dead-body
// KillInfo.KillerUin / BeKilledUin values for the same player).
constexpr Address PlayerStateUinOffset = 0x498ULL;
// InventoryPickup_DeadBody::KillInfo at +0x2688 (stride/layout from
// ScriptStruct KillInfo): KillerUin +0xA8, BeKilledUin +0x100, KillTime
// +0x18C, TeamId1 +0x1A4, TeamId2 +0x1A8, KillerCamp +0x1B4.
constexpr Address DeadBodyKillInfoOffset = 0x2688ULL;
constexpr Address KillInfoKillerUinOffset = 0xA8ULL;
constexpr Address KillInfoBeKilledUinOffset = 0x100ULL;
constexpr Address KillInfoMakerIsPlayerOffset = 0x11CULL;
constexpr Address KillInfoTakerIsPlayerOffset = 0x12CULL;
constexpr Address KillInfoKillTimeOffset = 0x18CULL;
constexpr Address KillInfoTeamId1Offset = 0x1A4ULL;
constexpr Address KillInfoTeamId2Offset = 0x1A8ULL;
constexpr Address KillInfoKillerCampOffset = 0x1B4ULL;
constexpr std::size_t DeadBodyKillInfoReadSize = 0x1B8ULL;
constexpr Address ContainerAutoPickOffset = 0x2269ULL;
constexpr Address ContainerAutoLootingOffset = 0x226AULL;
constexpr Address ContainerBaseBoxSearchTimeOffset = 0x23E0ULL;
constexpr Address ContainerBaseItemSearchTimeOffset = 0x23E4ULL;
constexpr Address ContainerHasEndAudioOffset = 0x256CULL;
constexpr Address ContainerIsEmptyOffset = 0x2628ULL;
constexpr Address ContainerSceneEquipOffset = 0x2629ULL;
}  // namespace coord_current

// ACE 影子回调匿名区偏移与 0 号表槽位；被 coord_shadow.hpp 的 ShadowContext
// 使用。 ACE shadow callback anonymous region offsets (2026-12-25 live
// capture). Runtime region base = [Base + coord_current::CallbackSlotRva] -
// CallbackEntryOffset.
namespace coord_shadow {
using Address = std::uint64_t;

constexpr Address CallbackEntryOffset = 0x6A210ULL;
constexpr Address Path1DisabledOffset = 0xFC6F0ULL;
constexpr Address FlsIndexOffset = 0xFC6F4ULL;
constexpr Address AesConstantsOffset = 0xFC700ULL;
constexpr std::uint32_t AesConstantCount = 46u;
constexpr Address Path1ContextOffset = 0x100100ULL;
constexpr Address AnchorThreadHandleOffset = 0x100148ULL;
constexpr Address AesEnableOffset = 0x100150ULL;
constexpr Address Ymm15RamPtrOffset = 0x100160ULL;
constexpr Address Ymm15MacTagOffset = 0x100168ULL;
constexpr Address SelfBaseOffset = 0x100170ULL;
constexpr Address Layer1ModeOffset = 0x1001C0ULL;
constexpr Address Layer2ModeOffset = 0x1001C1ULL;
constexpr Address EncodedManagerOffset = 0x100368ULL;
constexpr Address SegDeobf1DE30ColdXorOffset = 0xFF4E0ULL;
constexpr Address PxorTableOffset = 0x1089F0ULL;
constexpr Address CategorySlotMapOffset = 0x115E50ULL;

constexpr std::uint32_t CategoryMin = 0xC8u;
constexpr std::uint32_t CategoryMax = 0x102u;
constexpr std::uint32_t CategoryCount = 59u;
// 新 manager 首个字段即 key salt（各 slot handler 直接 xor [r14]）。
// map 指针表在 manager + 0x38 + slot * 8（见 generated_slot_tables.hpp）。
constexpr Address ManagerKeySaltOffset = 0x0ULL;

struct Bank0SlotInfo {
  std::uint64_t slot;
  std::uint32_t category_id;
  Address map_offset;
  Address key_array_offset;
  Address pxor_offset;
  Address seg_deobf_rva;
};

constexpr Bank0SlotInfo Bank0Slot0D{0x0DULL, 0xFBu,       0xFC78ULL,
                                    0x60ULL, 0x1073D0ULL, 0x2BE40ULL};
constexpr Bank0SlotInfo Bank0Slot29{0x29ULL,  0xE3u,       0xFD58ULL,
                                    0x130ULL, 0x107250ULL, 0x42530ULL};
constexpr Bank0SlotInfo Bank0Slot25{0x25ULL,  0xE2u,       0xFD38ULL,
                                    0x110ULL, 0x107290ULL, 0x3F5E0ULL};
constexpr Bank0SlotInfo Bank0Slot0E{0x0EULL,  0xE0u,       0xFC80ULL,
                                    0x120ULL, 0x1073C0ULL, 0x2C9B0ULL};

// Live entry 0x94FDAA0BA5 (anon+0x60BA5): slot 0x09, category 0xCA.
// Its map stores 333 16-byte values in 15 keyed chunks (getter 0x94FDAA9E70 ->
// 0x177A687C0 chunk pointer transform); chunk pointer table at map+0x50,
// keys at map+0x140, second-layer pxor at anon+0x107410.
constexpr std::uint64_t Slot09MapOffset = 0xFC58ULL;
constexpr std::uint64_t Slot09KeysOffset = 0x140ULL;
constexpr std::uint64_t Slot09PxorOffset = 0x107410ULL;
constexpr std::uint64_t Slot09PxorValue = 0x020F1F81C0A30E04ULL;
constexpr std::uint32_t Slot09Capacity = 0x14Du;
constexpr std::uint64_t Slot09ChunkTableOffset = 0x50ULL;
}  // namespace coord_shadow
