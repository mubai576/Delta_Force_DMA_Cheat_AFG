# SJZSDK1206 偏移更新记录

更新日期：2026-12-06
数据来源：`SJZ_SDK_DLL\SJZSDK\{Class,Struct,Enum,Function,Object}.cpp`（2026-12-06 02:05 dump）
更新范围：`Function/Function.cpp`、`Update/Update.cpp`、`Update/Update.h`、`Read/Read.cpp`、`struct.h`

## 一、SDK 差异结论

对比 `Offset\SJZSDK1130`：

- `Struct.cpp`：SHA-256 完全一致（`808071F5...E1702D`）
- `Enum.cpp`：SHA-256 完全一致（`3E48A2D9...C56992C`）
- `Class.cpp` / `Function.cpp` / `Object.cpp`：有差异，但变化集中在 `BP_*`、外观、UI 等叶子类；AFG 使用的 gameplay 类布局未变。

## 二、本次代码修改

### 1. 护甲 / 头盔（Update/Update.cpp）

`ArmorInfo`（`Struct.cpp`，元素步长 `0x88`）：

| 字段 | 偏移 |
|---|---:|
| `EquipmentType`（EEquipmentType：Helmet=1，BreastPlate=5） | `0x00` |
| `ItemID` | `0x08` |
| `ArmorHP` | `0x18` |
| `ArmorLevel` | `0x80` |

`EquipedArmorInfoArray` 位于 `CharacterEquipComponent + 0x1E8`，TArray 的 Count 位于 `+0x1F0`。

`Character::Update()` 与 `Character::UpdateBatch()` 现在：

1. 读取 `ArmorInfo.EquipmentType`，按 **Helmet=1 / BreastPlate=5** 识别头和甲，不再依赖固定元素下标。
2. 读取 `ItemID`、`ArmorHP`、`ArmorLevel`；注意现有函数名与实际 ID 段相反：`getArmorLevel()` 实际映射 `1101xx` 头盔，`getHelmetLevel()` 实际映射 `1105xx` 护甲。未命中时用 `ArmorLevel` 兜底。
3. 追加读取 `GPAttributeSetHealth`：
   - `ArmorHealth`：`0x68 + 0x08 = 0x70`
   - `HelmetArmorHealth`：`0x90 + 0x08 = 0x98`
   护甲/头盔 HP 在 `ArmorInfo` 不可用时用属性值兜底。
4. 按 `Draw.cpp` 的显示约定写回：`ArmorHP[0] / EquipTarryLevel[0]` 为头，`[1]` 为甲；`Read.cpp` 的雷达输出同步按此约定映射 `Head*` / `Armor*`。

旧代码的 `+0x30` / `+0xF0` 是更早的护甲布局，已废弃。

### 2. 武器 ID / 武器名（Update/Update.cpp、Read/Read.cpp、struct.h）

1206 SDK 的 `WeaponBase` 没有可直接读取的 `WeaponID` 字段；武器 ID 在：

```text
WeaponBase.ModularReplicateInfo.WeaponPartNodes   // Struct.cpp: ReplicateModularWeaponInfo.WeaponPartNodes @ +0x00
  -> WeaponBase + 0x8F0（TArray data）
  -> 首元素 GPModularWeaponPartNode.ItemID @ +0x00
```

实机验证（敌方角色）读到首元素 ItemID：

- `0x432136109` -> `18020000009`（勇士冲锋枪）
- `0x4317ACA8A` -> `18010000010`（AKS-74U）
- `0x432136101` -> `18020000001`（MP5）

对应实现：

- `struct.h` 增加 `Off.WeaponPartNodes = 0x8F0`、`Off.CurrentModularWeaponDesc = 0xAA0`、`Off.ModularWeaponDescPoorItemId = 0x158`。
- `Character::Bone_Prepare()` / `Bone_Read()` 对敌方角色 scatter 读取 `WeaponPartNodes`，取首元素 `ItemID` 作为 `WeaponID`。
- `Read.cpp` 本地玩家链同样读取 `WeaponPartNodes`，并保留 `CurrentModularWeaponDesc + 0x158` 兜底。
- 原 `Off.WeaponID = 0x900`（`ReplicateModularWeaponInfo.PoorItemId`）保留为兜底；该值在实测普通武器上为 0，不能作为武器名主路径。

### 3. 物品数量 `InventoryItemInfo.ItemCount`（Read/Read.cpp）

`InventoryItemInfo`（`Struct.cpp`，size `0x898`）：

- `ItemID`：`+0x10`
- `ItemSkinId`：`+0x30`
- `ItemCount`：`+0x38`

`ScatterBoxData()` 的两个盒子/尸体盒路径均从 `+0x30` 改为 `+0x38`。

### 4. 版本注释

`Function/Function.cpp` 中国服块注释更新为 `SJZSDK1206`，并补充上述武器字段偏移；其余 `Off` 主表数值不变。

## 三、仍未解决 / 保持原值

| 字段 | 当前值 | 原因 |
|---|---:|---|
| `FDFMCommonItemRow` | `0xE40` | 新版 `InventoryPickup` 物品改为 `PickupItemInfo`（`0x1310`），没有旧式“物品行指针” |
| `FFDFMCommonItemRow` | `0x538` | 新版 `InventoryItemInfo` 无 `ItemRow` 字段 |
| `FiringMode` / `WeaponAmmoCount` | `0x120+0xC` / `0x50` | `GPWeaponAttributeSetFireMode` / `GPWeaponAttributeSetWeaponAmmo` 在 1206 SDK 中为空类体，属性未导出 |
| `MapConfig` | `0x660` | `GPGameState` / `DFMGameState` 未导出 MapConfig 字段 |
| `bHasOpened` / `boxId` | `0x1C54` / `0x1C48` | BP 类字段，C++ SDK 不含；`PwdSum`/`Password` 已改用 SDK1206 原生字段（0x1200 / 0x12EC），详见 `OFFSET_UPDATE_SJZSDK1206_FEATURES.md` |
| `FActor` / `LastRenderTimeOnScreen` / `LastSubmitTime` | `0x210` / `0x2E8` / `0x2EC` | 原生字段，SDK 未导出 |

## 四、编译验证

```powershell
& "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe" `
  "D:\Project\DeltaForce\Delta_Force_DMA_Cheat_AFG\AFG-Cheat-SJZ.sln" `
  -p:Configuration=Release -p:Platform=x64 -m
```

结果：`0` errors；仅保留工程既有 `D9025` 警告（`/sdl` 被 `/GS-` 覆盖）。产物：`x64\Release\AFG-Cheat-SJZ.exe`。

## 五、实机冒烟

```powershell
cd "D:\Project\DeltaForce\Delta_Force_DMA_Cheat_AFG\x64\Release"
.\AFG-Cheat-SJZ.exe --backend local > "$env:TEMP\afg_verify.log" 2>&1
```

本次运行关键日志：

- `PID 30612`，模块基址 `5368709120`
- `[SCENE]` 进入 `Scene=3`，`Map=零号大坝`
- `[READ-FPS]` 约 `97–101 Hz`，无异常/崩溃
- 清理诊断输出后无 `[DBG-*]` 日志

护甲数值需在角色实际装备头盔/护甲的对局内最终确认；武器名已用敌方角色 `WeaponPartNodes` 首元素在运行日志中验证。
