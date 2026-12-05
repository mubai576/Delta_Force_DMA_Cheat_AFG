# 偏移与结构体关系（国服 · SJZSDK1130）

整理日期：2026-12-01
依据：`Function/Function.cpp` 的 `UpOff()`（国服块）、`Update/Update.cpp`、`Read/Read.cpp`，以及 `Offset/SJZSDK1130/Class.cpp`、`Struct.cpp`
说明：本文件只描述**国服**偏移；国际服/台服是另一套数值。

图例：

| 标记 | 含义 |
|---|---|
| ✅ | SDK 直接确认：类/结构体里字段名与偏移一致 |
| ⚠️ | 推断或替代字段：SDK 无同名/同义字段，靠结构规律或替代字段得到，需实机验证 |
| ❌ | SDK 未导出：沿用旧值，需特征码或实机重新定位 |
| 🟡 | 代码里写死的偏移，不在 `Off` 结构里 |

---

## 0. 全局入口（模块基址 → 世界）

```
DeltaForceClient-Win64-Shipping.exe 基址 Base
├─ Base + 0x1264B580 + 0x1008  ──→ UWorld                     Off.Uworld   ❌(全局RVA)
├─ Base + 0x1263C520           ──→ Matrix 容器                 Off.Matrix   ❌(全局RVA)
├─ Base + 0x1ECE8700           ──→ GNames（FName 索引表）      Off.GFName   ✅(全局RVA,2026-12-04实测)
└─ 指针解密器 GetNewPrt()：                                   🟡
      func_index = [Base + 0x12F4C3C0]
      open_enc   = [Base + 0x12F4C3C4]
      enc_param  = [Base + 0x12F4C3C8]
      func_ptr   = [[Base + 0x1264AEB0] + func_index*8]
```

### FName（类名）解析 — `GetFname()`

```
Index ─┬─ Block = Read(Base + GFName + 8*(Index >> 18) + 8)
       ├─ Page  = Block + 2*(Index & 0x3FFFF)
       ├─ Head  = Read<uint16>(Page)        // 长度 = Head >> 6
       └─ 字符串 = decrypt(Read(Page + 2, 1024), 长度)
```

`Off.FName = 0x24` —— UObject 内部 FName 的下标位置 ❌（SDK 不导出 UObject 头）。

### 矩阵（非加密路径）

```
Matrix 容器 + 0x20 ──→ + 0x280 ──→ FMatrix            🟡 Update.cpp:193
```
`Off.Matrix` 读出来若不是有效指针，就判定为「已加密」，此时相机走 PlayerCameraManager 的 ViewTarget，而不是矩阵。

---

## 1. UWorld 对象树（总图）

```
UWorld
 ├ 0x140 GameState ──→ ADFMGameState (DFMGameState/GPGameState)        ✅
 │        ├ 0x24  FName        → 类名（"BP_GameState_IrisSafeHouse_C" = 靶场）  ❌
 │        └ 0x660 + 0x10       → MapConfig 地图ID（大厅/零号大坝/…）    ❌
 │
 ├ 0x190 OwningGameInstance ──→ UGameInstance                          ✅
 │        └ 0x38 LocalPlayers (TArray<ULocalPlayer*>)                  ✅
 │             └ [0] + 0x0 UPlayer                                     ✅
 │                  └ 0x30 PlayerController ──→ APlayerController     ✅
 │                       ├ 0x3F0 AcknowledgedPawn → APawn（本地角色） ✅
 │                       ├ 0x400 MyHUD            → BaseHUD           ✅
 │                       └ 0x408 PlayerCameraManager                  ✅
 │                            └ 0x30D00 ViewTarget → FMinimalViewInfo（相机） ✅
 │
 ├ 0x30 NetDriver ──→ UNetDriver                                      ✅
 │        ├ 0x528 / 0x530  NetDriverArray / Count（加密时用）          ⚠️
 │        ├ 0x578 / 0x580  NetDriverArray2 / Count（未加密时用）       ⚠️
 │        └ 0x98 ServerConnection ──→ +0x30 PlayerController（回退路径）✅
 │
 ├ 0x158 Levels (TArray<ULevel*>) / 0x160 Count                       ✅
 │        └ ULevel + 0x90 Actors / +0x98 Count                        ❌(ULevel.Actors 未导出)
 │
 └ 0x90 StreamingLevels / 0x98（仅靶场路径拿 ULevels[0] 当 ULevel 用） ✅/⚠️
```

代码位置：`Update.cpp:115–250`（主链）、`Update.cpp:272–345`（加密时扫描每个 Level 的 Actors）、`Read.cpp:652–653`（本地角色 → 控制器 → 相机）。

> 注意 `Off.WorldArray = 0x90` 一值两用：主路径当 `ULevel.StreamingLevels`，靶场/扫描路径当 `ULevel.Actors`。SDK 中 `World.StreamingLevels` 确实是 0x90 ✅，但 `ULevel.Actors` 未导出，靶场路径依赖旧布局。

### PlayerController → 本地角色（Read.cpp:652 的写法）

```
APawn + 0x120 Owner ──→ APlayerController      Off.Controller ✅ (Actor.Owner)
```
`Off.Controller = 0x120` 名字叫 Controller，SDK 归属其实是 **Actor.Owner**（Pawn 的 Owner 就是它的控制器）。

---

## 2. 角色（APawn / GPCharacterBase / DFMCharacter）

```
角色对象 (Objaddr)
 ├ 0x390 PlayerState ──→ DFMPlayerState                  ✅ (Pawn.PlayerState)
 ├ 0x10F8 HealthComp ──→ GPHealthDataComponent            ✅
 ├ 0x1058 Blackboard ──→ GPBlackboardComponent            ✅
 ├ 0x180 RootComponent ──→ SceneComponent                 ✅ (Actor.RootComponent)
 ├ 0x3D0 Mesh ──→ SkeletalMeshComponent                   ✅ (CHARACTER.Mesh)
 ├ 0x3D8 CharacterMovement ──→ MovementComponent          ✅ (CHARACTER.CharacterMovement)
 ├ 0x25B0 CharacterEquip ──→ CharacterEquipComponent       ✅ (DFMCharacter.CharacterEquipComponentCache)
 ├ 0x1BC8 LastOwnerUin                                  ✅ (GPCharacter)
 ├ 0x3FC0 AICharacterTags                                ❌ (真人/AI 判定，SDK 未导出)
 └ 0x120 Owner ──→ Controller                             ✅ (Actor.Owner)
```

### 2.1 玩家状态 / 身份（Update.cpp:378–420，Read.cpp:654–656）

| Off 字段 | 值 | SDK 归属 | 状态 |
|---|---|---|---|
| `APlayerState` | 0x390 | Pawn.PlayerState | ✅ |
| `bFinishGame` | 0x4C8 | GPPlayerState 中无此字段（旧值 0x4D8 减 0x10） | ⚠️ |
| `TeamId` | 0x668 | GPPlayerState.TeamID | ✅ |
| `camp` | 0x66C | GPPlayerState.Camp | ✅ |
| `HeroID` | 0xA90 | DFMPlayerState.HeroId | ✅ |
| `PlayerNamePrivate` | 0x478 | PlayerState.PlayerNamePrivate | ✅ |

`PlayerNamePrivate` 是指针，指向 UTF-16 名字缓冲（`Update.cpp:521–527` 读 18 个 wchar）。

### 2.2 生命值链（Update.cpp:369–374、629–635）

```
角色 + 0x10F8 HealthComp ──→ GPHealthDataComponent
        └ 0x280 HealthSet ──→ GPAttributeSetHealth      ✅
                ├ 0x30  Health               (+0x8 现在读)    ✅ 属性位置
                ├ 0x48  MaxHealth            (+0x8 现在读)    ✅ 属性位置
                ├ 0x108 ImpendingDeathHealth (+0x8 现在读)    ✅ 属性位置
                └ 0x128 IsAlive              (+0x8 现在读)    ✅ 属性位置
```

GPAttributeSetHealth 每个属性元素为 `GPGameplayAttributeData`（间距 0x18）：

| 元素内偏移 | 字段 |
|---|---|
| +0x8 | `BaseValue` |
| +0xC | `CurrentValue` |

> ⚠️ **待定问题**：当前 `Off.Health` 等用「属性偏移 + 0x8」= BaseValue。旧 SDK 的 `+0x14` 对应的是当时的 CurrentValue 槽位；按新结构，等价位是 **+0xC**。若实机血条不动/恒满，改成 `+ 0xC`。

### 2.3 黑 Board / 武器指针（Read.cpp:671–681）

```
角色 + 0x1058 Blackboard ──→ GPBlackboardComponent
        ├ 0x5A8 CurrentWeapon ──→ WeaponBase     ✅
        ├ 0x663 bIsZooming（开镜）                ✅
        └ 0x664 bIsFiring（开火）                 ✅
```

---

## 3. 武器链

### 3.1 武器基本信息（Read.cpp:671–678）

```
WeaponBase
 ├ 0x8F0 ModularReplicateInfo (ReplicateModularWeaponInfo, 0xE8)
 │      └ +0x10 PoorItemId ─────────→ WeaponID = 0x900      ✅ 字段存在，⚠️ 语义替代
 ├ 0x9D8 ServerActorName (FName*) ──→ WeaponGUID = 0x9D8    ✅ 字段存在，⚠️ 语义替代(换枪检测)
 ├ 0x1278 CachedAttributeSetFireMode ──→ GPWeaponAttributeSetFireMode
 │      └ +0x120 + 0xC FiringMode                            ❌ 属性集未导出
 ├ 0x1280 CachedAttributeSetWeaponAmmo ──→ GPWeaponAttributeSetWeaponAmmo
 │      └ +0x50 WeaponAmmoCount                              ❌ 属性集未导出
```

### 3.2 弹速 / 后坐力链（Update.cpp:466–493）

```
CurrentWeapon
 ├ 0x440 UWeaponDataComponentFiring ──→ GPWeaponDataComponentFiring   ❌ SDK 无指向该组件的指针字段
 │      └ 0x580 FireRecoilMethod ──→ GPWeaponFireRecoilBase           ✅
 │             └ 0x38 FCFiring ──→ GPWeaponFuncComponentFiring        ✅
 │                    └ 0x1E0 CurrentFireMode ──→ GPWeaponFireModeBase ✅
 │                           └ 0xC8 Params ──→ GPWeaponFireModeParamsBase ✅
 │                                  └ 0x48 BulletBaseParam (WeaponBulletBaseInitParam)
 │                                         └ +0x24 InitSpeed ──→ 子弹初速 ✅
 │
 └ 0x280 FiringAnimOff (TArray)                                      ❌ 字段名不匹配
        └ 找类名 "WeaponFuncComponentFiringAnim" 的组件
               └ FireRecoil = 组件地址 + 0x2818                     ❌ 新组件无该 FRotator
```

---

## 4. 位置 / 骨骼 / 移动（Update.cpp:441–457、495–508、621–669）

```
角色 + 0x180 RootComponent ──→ SceneComponent
        ├ 0x168 RelativeLocation   ✅
        └ 0x178 RelativeRotation   ✅（Yaw 在 +0x17C）
角色 + 0x3D8 CharacterMovement
        └ 0x10C Velocity           ✅
角色 + 0x3D0 Mesh ──→ SkeletalMeshComponent
        ├ 0x760 CachedBoneSpaceTransforms（骨骼变换数组，DataPtr@+0 / Num@+0x8=75） ✅（本build实测；旧值0xA18在此build读出0）
        │      └ 骨骼 i 的 FTransform = BoneArray + i*0x30
        └ 0x210 ComponentToWorld (FTransform)             ✅ 原生字段；方框/骨骼世界坐标均验证正确
```

---

## 5. 护甲（Update.cpp:427–432）

```
角色 + 0x25B0 CharacterEquip ──→ CharacterEquipComponent
        └ 0x1E8 EquipedArmorInfoArray ──→ TArray<ArmorInfo>    ✅
                └ 元素 ArmorInfo（步长 0x88）
                      ├ 0x08 ItemID（uint64）
                      ├ 0x18 ArmorHP（float）
                      └ 0x80 ArmorLevel
```

> ✅ 2026-12-06 已按新布局适配：`数组 + 0x08` 取元素0 ItemID、`数组 + 0x88 + 0x08` 取元素1 ItemID；`+0x18` / `+0x88 + 0x18` 取 ArmorHP；`+0x00` 的 EquipmentType 为 Helmet=1 / BreastPlate=5，按类型归类后写入 Draw 的头/甲槽位。

---

## 6. 物资容器（盒子 / 尸体 / 掉落物）

### 6.1 容器物品数组（Read.cpp:715–775）

```
InventoryPickup_Container (盒子)
 ├ 0x2138 RepItemArray (ItemArray)                        ✅
 │        ├ 0x108 Items (TArray<Items*>)                  ✅ (ItemArray.Items)
 │        │      ├ 0x110 Count                            ✅
 │        │      └ 元素 Item，步长 = FInventoryItemInfo 0x898  ✅
 │        │             ├ 0x10 ItemID {Category, Sequence}
 │        │             ├ 0x38 ItemCount                   ✅ 代码已改为 +0x38（2026-12-06）
 │        │             └ 0x538 FFDFMCommonItemRow（物品行指针） ❌ 新结构无此字段
 │        └ （旧代码把 RepItemArray 当指针再偏移，= ItemArray 基址+0x108）
 ├ 0x2308 CurrentLootingPlayers (TArray)                  ✅
 └ 0x1C54 bHasOpened / 0x1C48 boxId                       ❌ BP 字段
```

### 6.2 物品行（表行数据）

`DFMCommonItemRow` 本身在 SDK 里有（`Struct.cpp:79374`），字段与 `Off.*` 完全对得上：

| Off 字段 | 值 | DFMCommonItemRow 字段 | 状态 |
|---|---|---|---|
| `FDFMCommonItemRow` | 0xE40 | （指向行数据的指针，SDK 无） | ❌ |
| `FFDFMCommonItemRow` | 0x538 | （InventoryItemInfo 里的行指针，SDK 无） | ❌ |
| `Name` | 0x18 | FText Name | ✅ |
| `GameItemType` | 0x48 | GameItemType | ✅ |
| `Quality` | 0x68 | Quality | ✅ |
| `Length` / `Width` | 0x74 / 0x78 | Length / width | ✅ |
| `InitialGuidePrice` | 0xDC | InitialGuidePrice | ✅ |

> 结论：**结构体字段没问题，缺的是「从物品对象拿到行指针」的那一跳**。新版物品只有 `ItemID{Category,Sequence}`，没有行指针，所以物品名/价格目前取不到。

### 6.3 尸体盒（Read.cpp:405–413、753–775）

```
尸体 + 0x10F8 HealthComp ──→ GPHealthDataComponent
        └ 0xD58 LootingBox ──→ 盒子 Actor                ✅
                └ + 0x180 RootComponent + 0x168 RelativeLocation − 0x1C   🟡
尸体类型还带 0x2B30 DeadBodyBoxInfo（8 字节结构）        ✅（Off 字段未被使用）
```

### 6.4 密码锁 / 拾取物

| Off 字段 | 值 | 说明 | 状态 |
|---|---|---|---|
| `PwdSum` | 0xDA0 | BP_Interactor_CodedLock | ❌ BP |
| `Password` | 0xD44 | BP_Interact_Computer* | ❌ BP |
| `FDFMCommonItemRow`（Pickup） | 0xE40 | AInventoryPickup 的物品行指针 | ❌ |
| `RootComponent` / `RelativeLocation` | 0x180 / 0x168 | 拾取物坐标 | ✅ |

---

## 7. HUD → 地图名（Read.cpp:19–38）

```
APlayerController + 0x400 MyHUD ──→ BaseHUD                ✅
        └ 0x490 HUDComponents (TArray, Count @ +0x498)     ✅
                └ 元素 ──→ BatchUIController
                        └ 0xB0 ChildControllers (Count @ +0xB8)  ✅
                                └ 元素 ──→ BaseUIController
                                        └ 0x88 View ──→ UObject
                                                └ 0x24 FName → 地图类名  ❌
```

## 8. 小地图 / 大地图对象（Read.cpp:544–570）

| Off 字段 | 值 | 用途 | 状态 |
|---|---|---|---|
| `preShouldDrawOffset` | 0x9CC | 地图对象上「是否绘制」标志 | ❌ |
| `MapinfoOffset` | 0x8A8 | 地图信息结构（尺寸/缩放） | ❌ |
| `CurrentScaleOffset` | 0x5B0 | 小地图当前缩放 | ❌ |

---

## 9. `Off` 字段总表（按归属结构分组）

### UWorld / GameState

| 字段 | 值 | 归属 | 状态 |
|---|---|---|---|
| Uworld | 0x1264B580+0x1008 | 全局 RVA | ❌ |
| Matrix | 0x1263C520 | 全局 RVA | ❌ |
| GFName | 0x1ECE8700 | 全局 RVA | ✅(2026-12-04实测) |
| GameState | 0x140 | World.GameState | ✅ |
| MapConfig | 0x660 | DFMGameState（无此字段） | ❌ |
| ULevelArray / _Count | 0x158 / 0x160 | World.Levels | ✅ |
| ULevel | 0xF8 | 未使用 | — |
| WorldArray / _Count | 0x90 / 0x98 | World.StreamingLevels；复用作 ULevel.Actors | ✅/❌ |
| NetDriver | 0x30 | World.NetDriver | ✅ |
| NetDriverArray(2) / _Count | 0x528/0x530、0x578/0x580 | UNetDriver 原生字段 | ⚠️ |
| ServerConnection | 0x98 | NetDriver.ServerConnection | ✅ |
| GameInstance | 0x190 | World.OwningGameInstance | ✅ |
| LocalPlayers | 0x38 | GameInstance.LocalPlayers | ✅ |
| UPlayer | 0x0 | 数组元素本身 | ✅ |

### PlayerController / Camera

| 字段 | 值 | 归属 | 状态 |
|---|---|---|---|
| PlayerController | 0x30 | LocalPlayer/Player.PlayerController | ✅ |
| APawn | 0x3F0 | PlayerController.AcknowledgedPawn | ✅ |
| MyHUD | 0x400 | PlayerController.MyHUD | ✅ |
| APlayerCameraManager | 0x408 | PlayerController.PlayerCameraManager | ✅ |
| ViewTarget | 0x30D00 | PlayerCameraManager.ViewTarget | ✅ |
| CameraCachePrivate | 0x32260 | PlayerCameraManager.CameraCachePrivate（未使用） | ✅ |

### Actor / Character

| 字段 | 值 | 归属 | 状态 |
|---|---|---|---|
| Controller | 0x120 | Actor.Owner | ✅ |
| RootComponent | 0x180 | Actor.RootComponent | ✅ |
| RelativeLocation / RelativeRotation | 0x168 / 0x178 | SceneComponent | ✅ |
| APLayerState | 0x390 | Pawn.PlayerState | ✅ |
| USkeletalMeshComponent | 0x3D0 | CHARACTER.Mesh | ✅ |
| CharacterMovement | 0x3D8 | CHARACTER.CharacterMovement | ✅ |
| Velocity | 0x10C | MovementComponent.Velocity | ✅ |
| BoneArray | 0x760 | SkeletalMeshComponent.CachedBoneSpaceTransforms | ✅（本build实测 DataPtr@+0/Num=75@+0x8；旧值0xA18读出0） |
| FActor | 0x210 | SceneComponent.ComponentToWorld（原生） | ✅（方框/骨骼投影均正确） |
| LastRenderTimeOnScreen / LastSubmitTime | 0x2E8 / 0x2EC | PrimitiveComponent 原生 | ❌ |
| HealthComp | 0x10F8 | GPCharacterBase.HealthComp | ✅ |
| GPAttributeSetHealth | 0x280 | GPHealthDataComponent.HealthSet | ✅ |
| Health / MaxHealth | 0x30+0x8 / 0x48+0x8 | GPAttributeSetHealth 属性 + BaseValue | ⚠️ |
| ImpendingDeathHealth | 0x108+0x8 | 同上 | ⚠️ |
| IsAlive | 0x128+0x8 | 同上 | ⚠️ |
| BlackBoard | 0x1058 | GPCharacterBase.Blackboard | ✅ |
| bIsZooming / bIsFiring | 0x663 / 0x664 | GPBlackboardComponent | ✅ |
| CurrentWeapon | 0x5A8 | GPBlackboardComponent.CurrentWeapon | ✅ |
| CharacterEquip | 0x25B0 | DFMCharacter.CharacterEquipComponentCache | ✅ |
| EquipedArmorInfoArray | 0x1E8 | CharacterEquipComponent | ✅ |
| LootingBox | 0xD58 | DFMHealthDataComponent | ✅ |
| LastOwnerUin | 0x1BC8 | GPCharacter | ✅ |
| AICharacterTags | 0x3FC0 | 未导出 | ❌ |
| DeadBodyBoxInfo | 0x2B30 | InventoryPickup_DeadBody（未使用） | ✅ |
| bFinishGame | 0x4C8 | 推断 | ⚠️ |
| TeamId / camp | 0x668 / 0x66C | GPPlayerState.TeamID / Camp | ✅ |
| HeroID | 0xA90 | DFMPlayerState.HeroId | ✅ |
| PlayerNamePrivate | 0x478 | PlayerState.PlayerNamePrivate | ✅ |

### Weapon

| 字段 | 值 | 归属 | 状态 |
|---|---|---|---|
| WeaponID | 0x900 | WeaponBase.ModularReplicateInfo(+0x8F0).PoorItemId(+0x10) | ⚠️ |
| WeaponGUID | 0x9D8 | WeaponBase.ServerActorName | ⚠️ |
| CachedAttributeSetFireMode | 0x1278 | WeaponBase | ✅ |
| FiringMode | 0x120+0xC | GPWeaponAttributeSetFireMode（未导出属性） | ❌ |
| CachedAttributeSetWeaponAmmo | 0x1280 | WeaponBase | ✅ |
| WeaponAmmoCount | 0x50 | GPWeaponAttributeSetWeaponAmmo（未导出属性） | ❌ |
| UWeaponDataComponentFiring | 0x440 | WeaponBase 无此指针字段 | ❌ |
| UGPWeaponFireRecoilBase | 0x580 | GPWeaponDataComponentFiring.FireRecoilMethod | ✅ |
| UGPWeaponFuncComponentFiring | 0x38 | GPWeaponFireRecoilBase.FCFiring | ✅ |
| UGPWeaponFireModeBase | 0x1E0 | GPWeaponFuncComponentFiring.CurrentFireMode | ✅ |
| UGPWeaponFireModeParamsBase | 0xC8 | GPWeaponFireModeBase.Params | ✅ |
| BulletBaseParam | 0x48+0x24 | WeaponBulletBaseInitParam.InitSpeed | ✅ |
| FiringAnimOff | 0x280 | 字段名不匹配 | ❌ |
| FireRecoil | 0x2818 | 新组件无该字段 | ❌ |

### 容器 / HUD / 地图

| 字段 | 值 | 归属 | 状态 |
|---|---|---|---|
| RepItemArray | 0x2138 | InventoryPickup_Container | ✅ |
| Items | 0x108 | ItemArray.Items | ✅ |
| FInventoryItemInfo | 0x898 | InventoryItemInfo 结构大小（步长） | ✅ |
| CurrentLootingPlayers | 0x2308 | InventoryPickup_Container | ✅ |
| FDFMCommonItemRow | 0xE40 | InventoryPickup 行指针 | ❌ |
| FFDFMCommonItemRow | 0x538 | InventoryItemInfo 行指针 | ❌ |
| bHasOpened / boxId | 0x1C54 / 0x1C48 | BP 字段 | ❌ |
| PwdSum / Password | 0xDA0 / 0xD44 | BP 字段 | ❌ |
| HUDarray | 0x490 | BaseHUD.HUDComponents | ✅ |
| ChildControllers | 0xB0 | BatchUIController | ✅ |
| View | 0x88 | BaseUIController | ✅ |
| preShouldDrawOffset | 0x9CC | 地图对象 | ❌ |
| MapinfoOffset | 0x8A8 | 地图对象 | ❌ |
| CurrentScaleOffset | 0x5B0 | 小地图对象 | ❌ |
| FName | 0x24 | UObject | ❌ |

---

## 10. 代码里其它硬编码偏移（不属于 `Off`）

| 位置 | 内容 | 说明 |
|---|---|---|
| `Update.cpp:70–107` `GetNewPrt()` | 0x12F4C3C0/04/08、0x1264AEB0 | 国服指针解密全局表 |
| `Update.cpp:193` | `Matrix + 0x20 + 0x280` | 矩阵容器 → FMatrix |
| `Update.cpp` 护甲读取 | `+0x00`(EquipmentType) / `+0x08`(ItemID) / `+0x18`(ArmorHP) / `+0x80`(ArmorLevel)，步长 `0x88` | ✅ 2026-12-06：按 Helmet=1/BreastPlate=5 识别，并用 `GPAttributeSetHealth +0x70/+0x98` 兜底 |
| `Update.cpp` / `Read.cpp` 武器 ID | `WeaponBase + 0x8F0` → `WeaponPartNodes` 首元素 `ItemID @ +0x00` | ✅ 2026-12-06：实测 18020000009/18010000010/18020000001；`+0x900` 仅兜底 |
| `Update.cpp:547` | 物品行 `+0x10` | DFMCommonItemRow.ItemID ✅ |
| `Read.cpp:1412/1457` | 物品数量 `+0x38` | ✅ 已适配 InventoryItemInfo.ItemCount |
| `Read.cpp` NetDriver 路径 | `NetPrt + 0x58`、`Count*2` | 未核实 |
| `Read.cpp:410` | 盒子坐标 `RelativeLocation − 0x1C` | 未核实 |
| `Read.cpp:19–38` | HUD 数组 Count `+8` | TArray 数量在指针后 8 字节 |
| `Update.cpp:505` | 骨骼 `BoneID*0x30` | FTransform 大小 0x30 ✅ |

---

## 11. 待确认 / 已知不一致

> **2026-12-01 决定：第 1–3 条暂不修改**，代码保持现有读法，待实机验证后再定。届时只需按本节列出的新偏移调整，不必重新梳理结构。

1. **生命值 +0x8 还是 +0xC**：新 `GPGameplayAttributeData` 中 BaseValue@+0x8、CurrentValue@+0xC。当前用 +0x8；旧版 +0x14 对应的是「当前值」槽位，因此更可能应该用 +0xC。进游戏看血条是否变化即可判定。
2. ~~物品数量 +0x30~~ → 2026-12-06 已改为 `InventoryItemInfo.ItemCount +0x38`。
3. ~~护甲布局~~ → 2026-12-06 已按 `ArmorInfo` 步长 0x88、ItemID@0x8、ArmorHP@0x18 适配。
4. **物品行指针**：新版 `InventoryItemInfo` 只有 `ItemID{Category,Sequence}`，没有行指针，物品名/价格无法直接从物品对象取到。
5. **`ULevel.Actors`**：SDK 未导出，靶场路径依赖 0x90 旧布局。
6. **未使用字段**：`Off.ULevel`、`Off.CameraCachePrivate`、`Off.DeadBodyBoxInfo` 在代码里没有读取点。

---

## 12. 地图雷达修复（2026-12-04）

### 12.1 正确的地图控件遍历路径（HudFramework）
旧路径 `MyHUD->HUDComponents@0x490->ChildControllers->View` 在本版本错误（0x490 只含 WeaponInputHUDComponent，无地图）。正确路径：
```
PlayerController +Off.MyHUD(0x400)         -> MyHUD (BaseHUD, BP_DFMHUD_C)
MyHUD +0x4A8                              -> NewHudManager (BP_SOLHudManager_C)
HudManager +0x130                         -> HudEntity
HudEntity +0x28                           -> TMap<FName, controller*> (Data=+0x28,Num=+0x30,Max=+0x34)
  逐元素 stride 0x18: +0x0=FName key, +0x8=controller*
   key=="MobileHUD_BigMap"  -> ctrl+0x228 = 大地图 view (WBP_Map_Main_PC_C, DFBigMapHUDView)
   key=="MobileHUD_MiniMap" -> ctrl+0x228 = 小地图 view (WBP_MiniMap_Mobile_C, DFMiniMapHUDView)
```
实机：MapObj=5346099216(WBP_Map_Main_PC_C)  Mini=641728741504(WBP_MiniMap_Mobile_C)。

### 12.2 地图 view 字段（DFMapBaseHUDView）
`WorldCenter@0x524`(FVector)、`WorldExtent@0x530`(FVector,半幅)、`CurrentScale@0x5B0`(float)、
`CurrentMapUVPos@0x5B4`(float×2 内联, [0,1] UV)、`bIsBigMap@0x7B9`、`preShouldDraw@0x9CC`(大地图开=1)、`MapView@0x7C8`、`MapBase@0x758`。

### 12.3 世界→地图投影（关键）
`WorldCenter/WorldExtent` 与角色坐标**不在同一坐标系**（实测 camNX=-1.55, camNY=5.18，玩家远在界外 → 直接用会全错）。
改用**平移法**（等价于加密坐标的平移校准）：
```
min      = WorldCenter - WorldExtent
pUV      = CurrentMapUVPos(小地图视图, 小地图以本人为中心 => 本人地图 UV)
trueSelf = min + pUV * (2*WorldExtent)         // 本人在“地图空间”的位置
offset   = trueSelf - ACamera.Location          // 每帧恒定 => 纯平移
// 任意实体：
uv       = (entityPos + offset - min) / (2*WorldExtent)
screen   = uv * ScreenSize                      // 大地图按全屏处理；若控件非全屏，需读 MapBase 几何校正
```
实测自洽：玩家移动 dx=96cm↔ΔUV=0.0006、dy=1072cm↔ΔUV=0.0067（吻合 2*WorldExtent），offset 恒为 ≈(354158,-786859)。

### 12.4 地图名误判（雷达门控）
真实对局中 `MapConfig` 读成 0 → `开关.当前地图=="大厅"`（但 `场景==3`）。而圆形雷达 `绘制雷达` 门控为 `当前地图!="大厅"` → 整块被关。
**修复**：门控改为 `(开关.场景==3 || 开关.当前地图!="大厅")`（Draw.cpp L196、L240）。大战场(true)时也放开 `GetMapObject` 调用（Read.cpp L548 去掉 `&& !开关.大战场`）。

