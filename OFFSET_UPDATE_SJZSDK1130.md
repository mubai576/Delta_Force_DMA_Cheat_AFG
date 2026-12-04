# SJZSDK1130 偏移更新记录（未更新项）

更新日期：2026-11-30
更新范围：[Function/Function.cpp](Function/Function.cpp) 中 `UpOff()` 的**中国服**块
数据来源：`Offset/SJZSDK1130/Class.cpp`（类布局）、`Struct.cpp`（结构体布局）

> 说明：本次只改了中国服块。国际服、台服没有对应版本的 SDK，未做任何改动。

---

## 一、完全未更新（保留旧值，SDK 中找不到对应字段）

| Off 字段 | 当前值 | 说明 |
|---|---|---|
| `Uworld` | `0x1264B580 + 0x1008` | 全局 RVA，SDK 不含全局变量；需特征码自行定位 |
| `Matrix` | `0x1263C520` | 同上 |
| `GFName` | `0x1ECE8700` | 2026-12-04 实测修正（旧 `0x12F50400` 已过期） |
| `MapConfig` | `0x660` | `GPGameState`/`DFMGameState` 中无导出的 MapConfig 字段（原生/改名） |
| `UWeaponDataComponentFiring` | `0x440` | `WeaponBase` 未导出指向 `GPWeaponDataComponentFiring` 的指针 |
| `FActor` | `0x210` | 原生 `ComponentToWorld`，SDK 未导出 |
| `LastRenderTimeOnScreen` | `0x2E8` | 原生字段 |
| `LastSubmitTime` | `0x2EC` | 原生字段 |
| `FDFMCommonItemRow` | `0xE40` | 新版 `InventoryPickup` 无物品行指针，物品改用 `ItemID{Category,Sequence}` |
| `FFDFMCommonItemRow` | `0x538` | `InventoryItemInfo` 中无物品行指针 |
| `bHasOpened` | `0x1C54` | BP 类字段（`BP_InventoryPickup_OpenBox_C`），C++ SDK 不含 |
| `boxId` | `0x1C48` | 同上 |
| `PwdSum` | `0xDA0` | BP 类字段（`BP_Interactor_CodedLock`） |
| `Password` | `0xD44` | BP 类字段（`BP_Interact_Computer*`） |
| `FireRecoil` | `0x2818` | 新版 `WeaponFuncComponentFiringAnim` 中已无该 FRotator 字段 |
| `FiringMode` | `0x120 + 0xC` | 新版武器 AttributeSet 类（`GPWeaponAttributeSetFireMode`）未导出属性 |
| `WeaponAmmoCount` | `0x50` | 同上（`GPWeaponAttributeSetWeaponAmmo` 未导出属性） |
| `FName` | `0x24` | SDK 未给出 UObject 头布局，无法核对，沿用旧值 |
| `UPlayer` | `0x0` | 设计上就是 0，无需更新 |

---

## 二、已更新但属于推断/替代字段（非 SDK 直接给出的同名偏移，需实机验证）

| Off 字段 | 新值 | 依据 |
|---|---|---|
| `bFinishGame` | `0x4C8` | SDK 无此字段；按 `PlayerState` 类整体上移 0x10 推断（旧 0x4D8） |
| `NetDriverArray` / `_Count` | `0x528` / `0x530` | 原生数组；按 `ServerConnection` 0x90→0x98 的 +8 偏移推断（旧 0x520/0x528） |
| `NetDriverArray2` / `_Count` | `0x578` / `0x580` | 同上（旧 0x570/0x578） |
| `WeaponID` | `0x900` | 替代字段：`WeaponBase.ModularReplicateInfo.PoorItemId`（0x8F0+0x10） |
| `WeaponGUID` | `0x9D8` | 替代字段：`WeaponBase.ServerActorName`，仅用于换枪检测 |
| `Health` / `MaxHealth` | `0x30+0x8` / `0x48+0x8` | 结构体 `GPGameplayAttributeData.BaseValue` 位于 +0x8（旧代码用 +0x14） |
| `ImpendingDeathHealth` / `IsAlive` | `0x108+0x8` / `0x128+0x8` | 同上 |
| `FInventoryItemInfo` | `0x898` | 新 `InventoryItemInfo` 结构大小（旧 0x5B0），作为数组 stride |
| `HUDarray` | `0x490` | 对应 `BaseHUD.HUDComponents` |
| `BoneArray` | `0xA18` | 对应 `SkeletalMeshComponent.CachedBoneSpaceTransforms`（旧注释写的是 MasterPoseComponent） |
| `WorldArray` | `0x90` | 对应 `World.StreamingLevels`；注意同一字段也被当作 `ULevel->Actors` 使用，ULevel 的 Actors 在 SDK 中未导出，靶场路径可能受影响 |

---

## 三、代码内其它硬编码偏移（不属于 `Off` 结构，本次未改）

| 位置 | 内容 | 说明 |
|---|---|---|
| `Update/Update.cpp` `GetNewPrt()` | 国服 `0x12F4C3C0 / 04 / 08`、函数表 `0x1264AEB0`；国际服 `0x13119D00 / 04 / 08`、`0x12809790` | 指针解密用的全局地址，SDK 不含，需特征码更新 |
| `Update/Update.cpp` 角色更新 | 护甲读取 `+0x30`（物品ID）、`+0xF0`（头盔）、`+0x18`（护甲值） | 新 `ArmorInfo` 为 ItemID@0x8、ArmorHP@0x18、元素大小 0x88；原硬编码基于旧结构，未适配 |
| `Update/Update.cpp` `UpItemRow()` | 行名读取 `+0x10`、`ItemCount +0x30` | 依赖“物品行指针”，新版无该指针，未适配 |
| `Read/Read.cpp` NetDriver 路径 | `NetPrt + 0x58`、`Count * 2` | 与 NetDriverArray 结构绑定，未核实 |
| `Read/Read.cpp` 盒子坐标 | `RootComponent + RelativeLocation - 0x1C` | 未核实新布局 |

---

## 四、未更新的版本块

- **国际服**（`if (开关.国际服)`）整块保持原值
- **台服**（`if (开关.台服)`）整块保持原值

---

## 五、验证状态

- 未完成编译验证：本机缺少两个第三方头文件，与本次改动无关：
  - `D3DX11tex.h`（旧版 DirectX SDK June 2010，`Imguibase/imguibase.h:14` 引用；工程里写死了 `C:\Program Files (x86)\Microsoft DirectX SDK (June 2010)\Include`）—— 导致 `Function/Function.cpp`、`Update/Update.cpp`、`Read/Read.cpp` 等都在预处理阶段就报 `error C1083`，**本次修改的 `UpOff()` 没能进入语法检查**。
  - `qrencode.h`（`Radar/Radar.h:4` 引用）—— `Radar/Radar.cpp` 报 `error C1083`。
- `Memory/Mem.cpp` **没有**报错：clean build 后 `x64/Release/Mem.obj` 正常生成；此前看到的 `xutility` 上下文是 `std::string(wstr.begin(), wstr.end())`（Mem.cpp:128，wchar_t→char 窄化）的警告上下文，不是阻塞错误。
- 本次仅修改数字字面量与注释，未改动逻辑。
- 已发现但**暂不修改**的结构不一致（生命值 BaseValue/CurrentValue、物品数量 +0x30/+0x38、护甲旧布局），详见 `OFFSET_STRUCTURE.md` 第 11 节；2026-12-01 决定保持现状，待实机验证。
