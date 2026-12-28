# AFG 目标架构：统一观测数据面

> 状态：分阶段实施中。R1、R2 基础能力和 R3 相机纵向切片已落地；完整目标仍以本提案为准
>
> 基线：`0dbd354`。本文描述目标结构，不把已迁移的局部切片等同于目标全部完成。重构前基线见 [ARCHITECTURE.md](ARCHITECTURE.md)，当前进度见 [REFACTOR_STATUS.md](REFACTOR_STATUS.md)。
>
> 分阶段实施顺序、验收入口和回滚规则见 [REFACTOR_PLAN.md](REFACTOR_PLAN.md)。

## 1. 目标与约束

目标运行模型是“下层推送、上层读取”：

- 采集、读取、解密模块把已经解释完成的事实推送到统一观测数据面。
- 渲染、瞄准、雷达和可见性功能只调用观测数据面的只读视图，不直接访问内存后端、读取器或 `GData`。
- 读取器和功能模块互不依赖。新增消费者不修改生产者，替换读取后端不修改消费者。
- 保留 Scatter、链式读取、多轮依赖读取和不同数据流不同刷新率，不用逐字段同步 `Read()` 换取形式统一。

以下内容不在本提案范围内：

- 不把所有数据塞进一个巨型结构体。统一的是契约、所有权和生命周期，不是字段容器。
- 不在进程内引入运行时字符串消息总线。数据流按类型静态声明。
- 不让数据面主动回调功能模块。数据面只保存快照；上层在需要时取当前视图。
- 默认不保证所有流来自同一采集时刻；视图必须显式暴露各流的修订号和采集时间。
- 不改雷达服务端的部署边界和浏览器轮询模型，只改桌面端生产与映射方式。

## 2. 四类数据必须分开

| 类别 | 含义 | 所有者 | 示例 |
|---|---|---|---|
| 观测事实 | 从游戏世界读取并规范化后的只读事实 | 采集 Pipeline → 观测数据面 | 世界、玩家、相机、容器、物品、场景几何 |
| 派生结果 | 基于观测事实计算出的功能结果 | 对应功能或独立计算服务 | 屏幕投影、可见性、地图坐标、雷达 DTO |
| 控制状态 | 描述系统希望采取的动作 | 控制面 | 当前瞄准目标、扳机意图、输入命令 |
| 配置与诊断 | 用户设置、构建配置、运行统计 | 各自基础设施服务 | 绘制开关、武器参数、读取命中率和线程统计 |

只有第一类进入统一观测数据面。派生结果不得回写事实，控制状态也不得伪装成观测数据。

## 3. 目标总数据流

```mermaid
flowchart TD
    Game["游戏进程内存"]
    Backend["Memory.Backend<br/>ATK / VMM 实现"]
    Readers["Game.Readers<br/>世界、角色、相机、容器、场景读取"]
    Codecs["Decode / Coordinates<br/>纯算法、会话密钥、捕获与回退"]
    Pipeline["Acquisition.Pipelines<br/>读取计划、批量执行、规范化"]
    Plane[("Observation Data Plane<br/>版本化只读快照")]
    Control[("Control Plane<br/>目标与动作状态")]
    Overlay["Overlay<br/>绘制"]
    Aim["Aiming<br/>目标选择、预判、输入"]
    Radar["RadarLink<br/>协议映射与发送"]
    Visibility["Visibility<br/>模型与射线计算"]

    Game --> Backend
    Backend --> Readers
    Readers <--> Codecs
    Readers --> Pipeline
    Pipeline -->|"发布完整流快照"| Plane
    Plane -->|"只读 View"| Overlay
    Plane -->|"只读 View"| Aim
    Plane -->|"只读 View"| Radar
    Plane -->|"只读 View"| Visibility
    Aim -->|"TargetSelection"| Control
    Control -->|"只读视图"| Overlay
    Control --> Aim
```

数据只沿一个方向进入观测数据面。功能之间需要交换派生结果时，通过各自明确的只读服务或控制面，而不是相互写全局变量。

## 4. 目标项目结构

下面是目标逻辑结构，也是后续拆分静态库和工程依赖的边界。它不要求第一天完成所有文件移动。

```text
项目根目录/
├── App/                              # 组合根与进程生命周期
│   ├── main.cpp
│   ├── AppRuntime.*                  # 组装后端、数据面、Pipelines 和功能
│   ├── CompositionRoot.*
│   └── WorkerHost.*                  # 统一启停、退出与 join
│
├── Core/                             # 无业务语义的基础类型
│   ├── Math/                         # 向量、矩阵、变换
│   ├── Time/                         # 单调时间与时间戳
│   └── Types/                        # EntityId、SessionId、WorldEpoch、ValidState
│
├── Data/                             # 只包含模型和存储契约，不依赖读取与后端
│   ├── Model/                        # 规范化领域模型
│   │   ├── Entity.h
│   │   ├── PlayerEntity.h
│   │   ├── ContainerEntity.h
│   │   ├── CameraState.h
│   │   └── SceneGeometry.h
│   ├── Observation/                  # 统一观测数据面
│   │   ├── ObservationStore.*
│   │   ├── ObservationView.*
│   │   ├── ObservationPublisher.*    # 只交给采集侧
│   │   └── StreamEnvelope.h
│   └── Control/                      # 独立控制面
│       ├── ControlStore.*
│       ├── TargetSelection.h
│       └── InputIntent.h
│
├── Platform/                         # 外部环境适配，不含游戏业务语义
│   ├── Memory/
│   │   ├── Contracts/                # MemorySession、ReadPlan、BatchResult、能力接口
│   │   └── Atk/                      # ATK / LeechCore / VMM 实现
│   ├── Input/                        # KmBox Net、KmBox BPro、SendInput
│   ├── Rendering/                    # Win32、DX11、ImGui 初始化与呈现
│   ├── Configuration/                # Backend.ini、Config.ini、WeaponConfig.ini
│   └── Diagnostics/                  # Logger、指标与性能统计
│
├── Game/                             # 游戏知识：布局、解码、语义读取
│   ├── Build/                        # BuildProfile、偏移、RVA、签名和类名规则
│   ├── Decode/                       # 无 I/O 的解码算法
│   │   ├── PositionCodec.*           # 坐标块变换
│   │   ├── PointerCodec.*            # 保护指针恢复
│   │   └── NameCodec.*               # FName 解码
│   ├── Coordinates/                  # 坐标解析策略，不依赖 ATK 全局状态
│   │   ├── PositionResolver.*        # 对上层提供批量解析
│   │   ├── CaptureSource.*           # 可选捕获能力
│   │   ├── LocalDecodeSource.*
│   │   └── ReplicatedMovementSource.*
│   └── Readers/                      # 把字节解释为规范化领域对象
│       ├── WorldReader.*
│       ├── CharacterReader.*
│       ├── CameraReader.*
│       ├── ContainerReader.*
│       ├── ItemReader.*
│       ├── PlayerNameReader.*
│       └── SceneGeometryReader.*
│
├── Acquisition/                      # 采集编排，不包含格式算法和功能语义
│   ├── ReadPlanCoordinator.*         # 合并、排序并执行多轮读取计划
│   └── Pipelines/
│       ├── WorldPipeline.*
│       ├── CharacterPipeline.*
│       ├── CameraPipeline.*
│       ├── ContainerPipeline.*
│       └── ScenePipeline.*
│
├── Features/                         # 只消费数据面或控制面
│   ├── Overlay/                      # ESP、地图和战术面板
│   ├── Menu/                         # 菜单与配置交互
│   ├── Aiming/
│   │   ├── TargetSelector.*          # ObservationView → TargetSelection
│   │   ├── AimController.*           # 目标 + 本人/相机 → 输入意图
│   │   └── AimExecutor.*
│   ├── RadarLink/                    # ObservationView → 雷达 DTO → WebSocket
│   └── Visibility/                   # 静态模型 + 场景 + View → 可见性结果
│
├── Protocol/
│   └── Radar/                        # 桌面与服务端共享的协议约定/版本
├── Server/                           # 独立 RadarServer.exe，不链接桌面模块
├── web/                              # 浏览器端静态前端
├── assets/                           # maps、avatars、models、fonts
├── third_party/                      # ImGui、PhysX 等第三方依赖
├── tests/                            # 各静态库的契约、算法与集成测试
├── tools/
└── docs/
```

`Core`、`Data` 和 `Platform` 不包含玩家、武器或地图规则。`Game` 不包含线程调度、全局发布或界面逻辑。`Acquisition` 负责何时读和如何提交，不重新实现解码算法。`Features` 不包含任何 `Memory` 或 `Game.Readers` 头文件。

## 5. 模块依赖规则

```mermaid
flowchart LR
    App --> Acquisition
    App --> Features
    App --> PlatformImplementations["Platform 实现"]

    Acquisition --> DataPlane["Data.Observation"]
    Acquisition --> GameReaders["Game.Readers"]
    Acquisition --> ReadPlanCoordinator

    GameReaders --> DataModel["Data.Model"]
    GameReaders --> GameBuild["Game.Build"]
    GameReaders --> GameDecode["Game.Decode"]
    GameReaders --> Coordinates
    GameReaders --> MemoryContracts["Memory.Contracts"]

    Coordinates --> GameDecode
    Coordinates --> GameBuild
    Coordinates --> MemoryContracts

    MemoryAtk["Memory.Atk"] -. "实现" .-> MemoryContracts
    DataPlane --> DataModel
    ReadPlanCoordinator --> MemoryContracts

    Features --> DataPlane
    Features --> DataModel
    Features --> ControlPlane["Data.Control"]
    Features --> Presentation["Rendering / Input 接口"]
```

必须通过工程/静态库依赖强制以下规则：

1. `Platform.Memory.Atk` 是实现，只由 `App` 链接；读取规划、功能和数据模型不链接它。
2. `Data.Observation` 不依赖 `Game`、`Memory`、`Platform` 或任何 `Feature`。
3. `Game.Decode` 不调用内存读取、不启动线程、不读写全局数据面，只接受输入参数并返回结果。
4. `Game.Coordinates` 决定捕获、本地解码和回退的顺序，但通过 `Memory.Contracts` 和可选能力访问环境，不引用 ATK 全局变量。
5. `Acquisition` 是唯一可取得 `ObservationPublisher` 的业务模块。
6. `Features` 只取得 `ObservationReader`、`ControlReader/Writer` 和平台服务接口，不取得发布观测数据的能力。
7. `Server` 不链接桌面静态库，只与桌面端通过网络共享 `Protocol/Radar` 约定。

只在一个 `vcxproj` 中建立目录无法真正执行这些规则。目标结构应把稳定边界拆为静态库或独立模块工程，由 `App` 作为组合根链接。

## 6. 统一观测数据面的内部形状

数据面不提供一个全局 `WorldData` 结构，而是保存一组按主题划分的不可变数据流：

| 数据流 | 内容 | 典型生产者 |
|---|---|---|
| `WorldStream` | 进程/Build/Session 标识、世界与地图、关卡和实体索引 | `WorldPipeline` |
| `LocalPlayerStream` | 本人实体 ID、队伍、武器、弹药、开镜和开火状态 | `CharacterPipeline` |
| `CharacterStream` | 玩家/AI 的稳定 ID、关系、位置、移动、生命、护甲、装备、骨骼 | `CharacterPipeline` |
| `CameraStream` | 相机变换、视场、投影矩阵、屏幕尺寸及有效状态 | `CameraPipeline` |
| `ContainerStream` | 容器、死亡盒及所属物品 | `ContainerPipeline` |
| `LootObjectiveStream` | 地面物资、密码锁、撤离点等目标 | `WorldPipeline` / `ItemPipeline` |
| `SceneGeometryStream` | 从运行时场景获取的物理场景或地图模型输入 | `ScenePipeline` |

每个数据流都包含一个轻量信封：

```text
StreamEnvelope<T>
  epoch       当前进程、世界和构建版本
  revision    当前数据流的单调修订号
  capturedAt  生产者完成采样的单调时间
  publishedAt 提交到数据面的时间
  validity    Valid / Partial / Unavailable
  reason      不可用或部分缺失的原因
  payload     不可变 T<>
```

一次 `ObservationView` 读取固定当前各流的共享快照指针和 `WorldEpoch`。消费者持有的视图在后续发布后仍保持有效，无需持有全局共享锁。视图中的角色与相机可能是不同修订号，消费者可检查时间；需要严格同帧的算法必须自行声明所需流版本或由专用帧提交器提供。

统一数据模型至少规范以下语义：

- 实体通过稳定 `EntityId` 关联，不暴露对象地址。
- 位置统一为世界坐标和明确单位；地图、屏幕和雷达坐标由消费者投影。
- 生命、头盔和护甲是具名结构，不使用元素下标约定。
- 自己、队友、敌人和未知关系由规范化阶段确定。
- `unavailable` 与数值 `0`、空集合和默认构造严格区分。
- 原始地址、捕获 ID、解密路径和读取耗时属于诊断信息，不进入功能读取的领域模型。

## 7. 下层生产与批量读取流程

读取与解密仍需要多轮批量执行。Reader 不在内部直接逐字段调用 `Read()`，而是声明读取计划和消费结果。

```mermaid
sequenceDiagram
    participant Scheduler as Pipeline Scheduler
    participant Reader as Game Reader
    participant Coord as PositionResolver
    participant Batch as ReadPlanCoordinator
    participant Memory as MemorySession
    participant Plane as ObservationStore

    Scheduler->>Plane: view() 获取当前 WorldStream 与 epoch
    Scheduler->>Reader: plan(world, epoch)
    Reader-->>Scheduler: ReadPlan（多轮、可依赖）
    Scheduler->>Coord: appendPositionTasks(componentIds)
    Coord-->>Scheduler: 捕获查询或本地解码子计划
    Scheduler->>Batch: execute(mergedPlan)
    Batch->>Memory: execute(round 1...n)
    Memory-->>Batch: BatchResult（每项完成状态）
    Batch-->>Reader: apply(results)
    Reader-->>Scheduler: 规范化领域快照
    Scheduler->>Plane: publish(epoch, CharacterStream)
```

关键约束：

- `Memory.Contracts` 提供后端无关的读取计划、依赖轮次、每项完成状态和可选能力，不暴露 VMM 句柄或标志。
- `ReadPlanCoordinator` 在同一个采集节拍内合并读取请求，保留 Scatter 和链式批量读取的效率。
- `CharacterReader`、`CameraReader` 等只负责“读哪些地址、如何解释字节、如何校验并转成领域对象”，不发布全局数据。
- `PositionResolver` 把捕获、本地解密和明文/复制移动数据作为内部来源统一编排。调用方只提交组件集合、接收结果，不知道本次由哪条来源命中；来源仅记录到诊断。
- 解码器保持为纯算法。会话密钥获取、重试、缓存、版本验证和回退选择由 `Game.Coordinates` 负责。
- Pipeline 只在完整构建某个流后发布新修订。已发布对象不可修改；下一次读取构建新对象再交换。

## 8. 上层消费流程

### 8.1 绘制

`Overlay` 每帧只调用一次 `ObservationView`，复制共享指针后执行投影和绘制。它不再读取 `CamLock`、`DrawA/B/C` 或 `PlayerLock`，也不修改观测数据。

如菜单需要读取刷新率、命中率等运行统计，从 `Diagnostics` 读取，不把统计数据加入世界模型。

### 8.2 瞄准与控制

```mermaid
flowchart LR
    View["ObservationView<br/>角色、本人、相机"] --> Selector["TargetSelector<br/>独立线程/节拍"]
    Selector -->|"发布 TargetSelection"| Control[("ControlPlane")]
    Control --> Controller["AimController<br/>预判、平滑、压枪、扳机"]
    View --> Controller
    Controller -->|"InputIntent"| Executor["AimExecutor"]
    Executor --> Input["KmBox / SendInput"]
    Control -->|"当前目标 ID"| Overlay["Overlay 只做高亮"]
```

- 目标选择不再由 `Draw()` 完成，也不再把完整 `Character` 复制进 `TargetLock`。
- `TargetSelection` 使用 `EntityId` 引用目标，并携带选择时间、瞄准骨骼/点和失效原因。
- `AimController` 在执行前通过新的 `ObservationView` 校验目标仍存在、仍有效且世界 epoch 未变。
- `Overlay` 只读取控制面来显示当前选择，不参与选择。

### 8.3 雷达

雷达线程取得一个 `ObservationView`，由纯映射层生成协议 DTO，再压缩并通过 WebSocket 发送。协议 DTO 不属于统一观测模型；协议版本、字段限制和房间号属于 `Protocol/Radar` 与 `RadarLink`。

服务端和网页端链路保持现状：服务端仍保存每房间最新状态并生成网页契约，浏览器继续轮询。桌面端不再从三个全局锁分别拼装雷达输入。

### 8.4 模型可见性

`SceneGeometryReader` 负责把需要从游戏进程取得的场景事实发布为观测数据或被功能读取的资源快照。`Visibility` 只做模型加载、射线和可见性计算，不直接读取 VMM 或游戏偏移。计算结果由 `Visibility` 自己持有并暴露只读查询，不写回观测数据面。

## 9. 世界切换与线程生命周期

进程、世界或构建版本变化时，数据面推进新的 `WorldEpoch`：

1. 新的 `WorldStream` 发布前，数据面封存旧 epoch，旧 epoch 的后续发布被拒绝。
2. 新视图中尚未产生新数据的流表现为 `Unavailable`，不沿用上个世界的实体。
3. Pipeline、坐标缓存、RTModel 可见性和功能派生缓存只保留 epoch 对应的数据。
4. 功能在新的视图中第一次看到新 epoch 时清空自己的派生状态，不分别依赖 `Map::ResetForWorld`、`OnWorldChanged` 等零散入口。

`App.WorkerHost` 统一管理所有后台任务的创建、就绪、停止和回收。采集 Pipeline 每轮可被停止信号中断；坐标捕获和解码池由 `PositionResolver` 内部拥有并实现完整生命周期。目标、雷达和可见性等任务只持有数据面读取接口及必要的平台接口。

## 10. 当前目录到目标目录的映射

| 当前模块 | 目标归属 | 迁移要求 |
|---|---|---|
| `main.cpp` 中的连接、线程与退出 | `App/`、`Platform/Memory/Atk` | 入口只负责组合；启动和停止由统一运行时管理 |
| `Memory/Mem.*`、`Backend.*`、`Atk*` | `Platform/Memory/Contracts` 与 `Platform/Memory/Atk` | 从公共头文件中移除 VMM 句柄、标志和全局会话字段 |
| `Update/` 的领域对象 | `Data/Model` | 移除 `Scatter_Prepare/Read` 和直接内存访问 |
| `Update/` 中世界、角色、物品读取 | `Game/Readers`、`Game/Build` | 转成计划/结果式 Reader，不更新 `GData` |
| `Read/Read.cpp` 的各采集线程 | `Acquisition/Pipelines` | 线程只调度 Reader 并发布数据流 |
| `Read/Coordinates.*`、`CoordCapture.*`、`Coord1203/` | `Game/Coordinates`、`Game/Decode`、`Game/Build` | 算法、来源、会话策略和世界生命周期分离 |
| `Read/Coord1203/coord_types.hpp` 的 Reader 回调 | `Platform/Memory/Contracts` | 泛化声明式 Span/批处理；ATK Chain 作为后端能力实现 |
| `Function/GetFname` 及名称解密 | `Game/Readers/PlayerNameReader`、`Game/Decode/NameCodec`、`Data.Model` | `Function` 不再承担读取与解密 |
| `Draw/Draw.cpp` | `Features/Overlay` 与 `Features/Aiming/TargetSelector` | 先拆目标选择，再迁移绘制读取 |
| `AimBot/`、`KmBox/` | `Features/Aiming`、`Platform/Input` | 控制算法与输入设备实现分离 |
| `RTModel/` | `Game/Readers/SceneGeometryReader`、`Features/Visibility` | 区分场景采集和模型/射线计算 |
| `Radar/Radar.cpp` 的采集转换和发送 | `Features/RadarLink`、`Protocol/Radar` | 从视图做纯映射，不再读取多个 `GData` 锁 |
| `Menu/` | `Features/Menu` | 使用配置服务和平台渲染接口 |
| `Function/` 的配置、日志和通用数据 | `Platform/Configuration`、`Platform/Diagnostics`、资源数据 | 不留在通用工具大杂烩中 |
| `Server/`、`web/` | 保持独立部署 | 只更新协议表或契约测试 |

## 11. 推荐实施顺序

不进行一次性的目录大搬迁。先在现有工程中建立可编译的目标模块和窄接口，再逐条数据流切换，避免行为和性能同时变化。

1. 建立 `Core`、`Data.Model`、`Data.Observation`、`Data.Control` 和 `Platform.Memory.Contracts`，用当前实现提供适配器。
2. 选择相机流做第一条完整纵向切片：`CameraPipeline` 发布快照，Draw、Aim 和可见性改为读取视图；验证 Scatter 性能和世界切换。
3. 迁移坐标子系统：`PositionResolver` 统一捕获、解密和回退，角色 Pipeline 只接收解析后的位置并发布 `CharacterStream`。
4. 迁移角色消费者：先把目标选择移出 Draw 并写入控制面，再迁移 Draw、雷达和可见性。
5. 迁移容器、物资、目标和运行时场景流，逐步删除 `DataA/DataB`、`DrawA/B/C`、`CamLock` 和 `PlayerLock`。
6. 删除只供旧路径使用的全局 `GData`、跨模块 `extern`、`Function` 杂项接口和旧适配器。

每一步的验收重点是依赖方向和运行行为，不是目录名称：

- 功能模块的包含路径和链接依赖中不存在 `Memory.Atk`、`Game.Readers`。
- 游戏模型和功能模块不包含 `VMMDLL_*`、`DmaData`、ATK 句柄或捕获协议类型。
- 只有 Acquisition 能发布观测流；所有已发布流对象保持不可变。
- 同节拍读取仍合并为多轮批量计划，不因分层退化为逐字段同步读取。
- 世界切换只通过 `WorldEpoch` 改变；消费者不再分别清理生产者全局变量。
