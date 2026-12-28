# AFG 架构重构实施状态

> 更新时间：2026-12-28
>
> 实施计划：[REFACTOR_PLAN.md](REFACTOR_PLAN.md)
>
> 目标架构：[TARGET_ARCHITECTURE.md](TARGET_ARCHITECTURE.md)
>
> 重构前基线：[ARCHITECTURE.md](ARCHITECTURE.md)、[REFACTOR_BASELINE.md](REFACTOR_BASELINE.md)

本文记录已经进入代码仓库的实现状态，不把“已创建接口”当成“已接入生产路径”。目标设备烟测和性能数据只有在具备 ATK 与游戏环境的主机上完成后，才计为通过。

## 1. 阶段状态

| 阶段 | 状态 | 已落地内容 | 尚未完成 |
|---|---|---|---|
| R0 | 离线基线完成 | `Release\|x64` 构建步骤、现有离线测试记录、数据面/内存契约/依赖方向护栏 | ATK 三模式、世界切换、长时间运行和性能基线仍需实机补录 |
| R1 | 完成 | `WorldEpoch`、不可变观测流信封、`ObservationView`、`ObservationStore`、独立控制面及并发/生命周期测试 | 后续阶段继续补充领域流 |
| R2 | 基础完成 | 后端无关 `MemorySession`、多轮 `ReadPlan`、逐项结果、会话失效语义、ATK 适配器及测试 | 声明式链式批量请求契约、线程上下文捕获命令接口仍需补齐 |
| R3 | 代码切片完成，待设备烟测 | 相机读取器、相机 Pipeline、运行时 Epoch、消费端统一读取、旧 `CamLock`/`GData` 相机交换字段和 `ScatterCamera` 已删除 | 约 120 Hz、世界切换、瞬时失败与性能对比需实机验证 |
| R4 | 未开始 | 无 | 统一坐标来源、纯解码边界、捕获命令契约和 `PositionResolver` 接入 |

## 2. R3 相机数据流

```mermaid
flowchart LR
    Raw["旧读取输入<br/>FCameraCacheEntry / MatrixPrt / 已加密"] --> Targets["CameraPipeline 目标提供器"]
    Targets --> Reader["Game.Readers.CameraReader"]
    Reader --> Session["MemorySession 批量 ReadPlan"]
    Reader --> Pipeline["Acquisition.CameraPipeline"]
    Pipeline -->|"valid / partial / unavailable + 读取时 Epoch"| Runtime["App.ObservationRuntime"]
    Runtime --> Store["Data.Observation.ObservationStore"]
    Store --> View["不可变 ObservationView"]
    View --> Access["App.LegacyCameraAccess 只读类型适配"]
    Access --> Consumers["Draw / AimBot / RTModel / Read / Function"]
```

实现约束：

- 只有 `CameraPipeline` 生成相机观测；旧 `ScatterCamera` 已删除。
- 每次批次读取通过 `ReadPlan` 执行。加密模式将 7 个 float 合并为同一批；明文模式将投影矩阵和相机结构合并为同一批。
- 读取结果先校验有限值、FOV 和零坐标，再发布 `CameraState`。
- 同一 Epoch 内瞬时失败保留上一次有效载荷，发布 `partial` 并保留原始采集时间与失败原因。
- 世界 Epoch 改变后清空最近有效值；新 Epoch 尚未有新样本时各流为 `unavailable`。
- 发布时携带读取前取得的 `WorldEpoch`。即使世界在读取结束到发布之间切换，`ObservationStore` 也会原子拒绝旧 Epoch 发布，旧结果不会被贴上新的 Epoch 标签。
- 内存会话在批次中变化时，`CameraReader` 返回 `session_changed`，Pipeline 清空缓存并发布 `unavailable`。
- `GData::ACamera`、`GData::AMatrix`、`CamLock` 和 `ScatterCamera` 已无源码引用。`FCameraCacheEntry` 与 `MatrixPrt` 仅保留为旧采集层向新读取器提供的原始地址输入。
- `App/LegacyCameraAccess` 只从同一份 `ObservationView` 拷贝数据，供尚未替换旧数学类型的消费端使用；它不写回观测数据面，也不形成第二生产路径。该类型适配层在 R7/R8 清理。

## 3. 当前验证证据

已在本地 `Release|x64` 环境执行并通过：

- `MSBuild .\AFG-Cheat-SJZ.sln -p:Configuration=Release -p:Platform=x64`：桌面程序与雷达服务端均构建成功。
- `tests/RunCameraPipelineTests.ps1`：加密/明文批量读取、非法样本、失败、会话变化、同 Epoch 最近有效值、世界切换清缓存、跨 Epoch 丢弃和全局观测访问。
- `tests/RunDataPlaneTests.ps1`：数据面并发、不可变视图、Epoch 拒绝旧发布和控制面。
- `tests/RunMemoryContractsTests.ps1`：多轮依赖读取、逐项状态、失败填充和会话失效。
- `tests/RunArchitectureChecks.ps1`：Core/Data 依赖边界、Features 禁止依赖以及旧相机路径防回归。
- R0 已列出的全部离线测试（除两项既有/前置依赖问题外）复跑通过，`node tests/WebConfigTests.mjs` 通过。

基线中的两项非新增问题保持原状：

- `RunPlayerArmorImGuiTests.ps1` 缺少前置 `_scratch\armor-display-confirm\obj`。
- `RunRadarServerTests.ps1` 的 `Host: localhost:` 既有边界失败。

## 4. 待执行的设备验收

R3 在进入 R5 之前仍需在目标机补录：

1. ATK 本地、QUIC 和 L2 模式启动及 `--probe`。
2. 进入对局、正常切世界、退回菜单、目标进程重启和 CR3 修复。
3. 相机稳定采样约 120 Hz；瞬时读取失败后投影无闪烁，世界切换后不沿用旧相机。
4. 对比 R0 的相机周期、IOCTL/周期、CPU 和渲染帧时间，确认没有结构性退化。
5. 正常退出与异常退出后确认相机线程、RTModel 射线线程和观测运行时生命周期完整回收。

## 5. 下一阶段入口

R4 开始前或过程中应先关闭 R2 的两个契约缺口：

1. 为 `ReadPlan` 增加声明式链式批量读取，完整表达 ATK 单批 fan-out，而不是用多个独立轮次替代。
2. 为线程上下文捕获定义后端无关的安装、轮询、移除和会话失效接口，ATK Wire 结构仅留在 `Platform.Memory.Atk`。

随后把现有坐标来源统一收敛到 `PositionResolver`，并继续保留现有捕获与本地解码环境变量行为。
