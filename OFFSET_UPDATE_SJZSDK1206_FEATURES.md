# SJZSDK1206 追加：容器 / 盒子 / 撤离点 / 密码门 / 电脑密码 偏移

更新日期：2026-12-06
数据来源：`SJZ_SDK_DLL\SJZSDK\{Class,Struct,Enum,Function,Object}.cpp`（2026-12-06 02:05 dump）
更新范围：`Function/Function.cpp`（仅中国服块）、`struct.h`、`Read/Read.cpp`、`Draw/Draw.cpp`、`Update/Update.h`

> 与 `Offset\SJZSDK1130` 对比：`Struct.cpp`、`Enum.cpp` 完全一致；`Class.cpp` 中 AFG 使用的 gameplay 类字段布局未变（12,729 个公共类 0 个字段偏移差异），差异集中在 `BP_*`、灯光、UI 等叶子类。本文列出的偏移全部可在 `SJZSDK\Class.cpp` 中直接核对。

## 一、本次更新的 Off 字段

| Off 字段 | 旧值 | 新值 | SDK 依据（Class.cpp） |
|---|---:|---:|---|
| `PwdSum` | 0xDA0 | **0x1200** | `Interactor_CodedLock::PwdSum` |
| `Password` | 0xD44 | **0x12EC** | `Interactor_Oscilloscope::Password`（电脑密码兜底） |
| `PwdDigitsNum` | — | **0x11C0** | `Interactor_CodedLock::PwdDigitsNum` |
| `PassWordCorrectType` | — | **0x1450** | `Interactor_CodedLock::PassWordCorrectType` |
| `bIsEmpty` | — | **0x2628** | `InventoryPickup_Container::bIsEmpty` |
| `bLooted` | — | **0x2A28** | `InventoryPickup_DeadBody::bLooted` |
| `PlayerExitId` | — | **0x978** | `PlayerExitBase::PlayerExitId` |
| `bIsTriggerActive` | — | **0xBA8** | `PlayerExitBase::bIsTriggerActive` |
| `bExitActive` | — | **0xC88** | `PlayerExitBase::bExitActive` |
| `ExitTriggerType` | — | **0x10A0** | `Interactor_ExitTrigger::TriggerType` |
| `ExitCountDownState` | — | **0x12D8** | `Interactor_ExitTrigger::CountDownState` |
| `EvacAreaSceneRoot` | — | **0x3C8** | `EvacAreaBase::SceneRoot` |
| `MorseCodePassword` | — | **0x178** | `InteractorOptHackPCMorseCodeExecuteComponent::Password`（SDK 未导出，按 ClassSize 384 - 基类 376 推断） |
| `GeneratePasswordVerify` | — | **0x108** | `InteractorGeneratePasswordComponent::VerifyPassword` |
| `DustbinBoxID` | — | **0x1238** | `Interactor_SingleItemContainer::DustbinBoxID` |
| `SafeBoxId` | — | **0x127C** | `Interactor_SingleItemContainer::SafeBoxId` |
| `CachedOpenBox` | — | **0x1268** | `Interactor_SingleItemContainer::CachedOpenBox` |
| `bFinished` | — | **0x1298** | `Interactor_SingleItemContainer::bFinished` |

仍未变化且已核对一致的字段：

| Off 字段 | 值 | SDK 依据 |
|---|---:|---|
| `RepItemArray` | 0x2138 | `InventoryPickup_Container::RepItemArray` |
| `CurrentLootingPlayers` | 0x2308 | `InventoryPickup_Container::CurrentLootingPlayers` |
| `DeadBodyBoxInfo` | 0x2B30 | `InventoryPickup_DeadBody::DeadBodyBoxInfo` |
| `LootingBox` | 0xD58 | `DFMHealthDataComponent::LootingBox` |
| `FInventoryItemInfo` | 0x898 | `InventoryItemInfo` 结构大小（Struct.cpp 末字段 `CustomLength@0x894`） |
| `Items` | 0x108 | `ItemArray::Items` |

## 二、代码行为变化

### 1. 密码门 / 电脑密码（Read.cpp Type 3）

- `BP_Interactor_CodedLock*`（含 `Interactor_MusicfestRadio`、`SiegeCodedDrawer` 等子类）：读 `Interactor_CodedLock::PwdSum @0x1200`，并用 `PwdDigitsNum @0x11C0` 补零显示（如 4 位密码 `0123`）。
- `BP_Interact_PC_*` / `BP_Interact_Computer*`：
  1. 先扫 `InteractorBaseProxy::OptExecuteComponents @0x1128` 与 `Actor::BlueprintCreatedComponents @0x280`；
  2. 找到 `InteractorOptHackPCMorseCodeExecuteComponent` 读 `Password @0x178`，或 `InteractorGeneratePasswordComponent` 读 `VerifyPassword @0x108`；
  3. 都没有时回退 `Interactor_Oscilloscope::Password @0x12EC`。
- 密码为 0 且无位数信息的对象不再绘制，避免在无密码电脑上显示 `密码: 0`。

### 2. 容器（Read.cpp Type 4）

- `boxId` 仍优先读原 BP 字段 `0x1C48`；不在 `[50,1000)` 时，依次用 `Interactor_SingleItemContainer::DustbinBoxID @0x1238`、`SafeBoxId @0x127C` 兜底。
- `已开容器` 判定：原 `bHasOpened @0x1C54` 之外，增加 `InventoryPickup_Container::bIsEmpty @0x2628`、`Interactor_SingleItemContainer::bFinished @0x1298` 兜底。

### 3. 盒子（Read.cpp Type 4/5）

- `DeadBodyBoxInfo @0x2B30` 与 `LootingBox @0xD58` 经 1206 SDK 核对无变化；`bLooted @0x2A28` 作为死亡盒子开启状态的原生字段已加入 Off，供后续使用。

### 4. 撤离点 / 拉闸点（Read.cpp Type 7、Update.h）

- `GActor::IsExit()` 增加 `PlayerExit`（不再只匹配 `BP_PlayerExit`）与 `EvacArea`（新版 `EvacAreaBase` / `EvacAreaActor_StateMachine`）。
- 读 `PlayerExitBase::bExitActive @0xC88`（缺失时 `bIsTriggerActive @0xBA8`）写入 `Exit.bIsTriggerActive`，供后续按状态着色/过滤使用。

## 三、编译与冒烟

编译：

```powershell
& "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe" `
  "D:\Project\DeltaForce\Delta_Force_DMA_Cheat_AFG\AFG-Cheat-SJZ.vcxproj" `
  /p:Configuration=Release /p:Platform=x64 /t:Build /nologo /v:minimal /clp:ErrorsOnly
```

结果：`0` errors。产物：`x64\Release\AFG-Cheat-SJZ.exe`。

冒烟（本地驱动 `--backend local`）：

- `[MAP-STAT] Map=零号大坝 ... Enc=2` 正常；
- `[READ-FPS]` 约 104–116 Hz；
- `[DRAW]` overlay_fps≈240，无崩溃。

> 说明：本次冒烟时角色处于 `Scene=3`（大厅/准备场景），当前场景没有密码门、容器、撤离点 actor，因此这些功能需进入实际对局后按地图确认；偏移本身全部来自 1206 SDK 类布局。
