# AFG 当前系统架构基线

> 基线提交：`0dbd354`（2026-12-28）
>
> 本文记录“当前已实现架构”（as-built），用于后续架构调整前对齐边界、数据流和改动影响面。它描述现状，不是目标架构；若代码结构与本文不一致，以源码为准，并在结构性变更时同步更新本文。
>
> 本文保留重构开始前的 R0 架构基线；R1–R3 已经把相机链路迁移到统一观测数据面，当前实施进度与差异见 [REFACTOR_STATUS.md](REFACTOR_STATUS.md)。本文中的 `ScatterCamera`、`CamLock` 和 `GData::ACamera/AMatrix` 描述的是重构前状态，不再是当前相机生产路径。
>
> 下一轮调整的目标结构、统一观测数据面和模块迁移方向见 [TARGET_ARCHITECTURE.md](TARGET_ARCHITECTURE.md)。

## 1. 架构结论

- 解决方案包含两个独立可执行程序：桌面客户端 `AFG-Cheat-SJZ.exe` 和雷达服务端 `RadarServer.exe`。二者不共享进程内存、全局对象或数据库，只通过 WebSocket/HTTP 网络协议协作。
- 桌面端是单进程、多线程的数据采集与控制程序。各采集线程把结果发布到进程内的 `GData` 共享区，绘制、瞄准、可见性计算和雷达上传分别消费这些快照。
- 服务端只负责接收雷达快照、按房间保存最新状态并托管网页；浏览器不直接连接桌面端，也不使用 WebSocket，而是轮询 `/api/state`。
- 位置获取默认走本地位置解码及已有字段回退；ATK 捕获缓存是由 `AFG_POSITION_CAPTURE=1` 显式开启的可选加速特性。只有显式启用且读取触发时才懒启动捕获线程，因此默认流程不安装探针、不启动该线程。
- 当前模块划分主要依靠目录、线程和锁约定，而不是严格的接口层。尤其需要注意：**瞄准目标的选择发生在渲染线程 `Draw()` 中，`AimThread` 只消费选择结果**。

## 2. 部署视图与系统边界

```mermaid
flowchart LR
    subgraph ClientHost["桌面客户端主机"]
        Game["DeltaForceClient-Win64-Shipping.exe"]
        AtkRuntime["ATKd / ATK.dll / leechcore_device_atk.dll / vmm.dll"]
        Desktop["AFG-Cheat-SJZ.exe<br/>采集、快照、覆盖层、瞄准控制"]
        Input["KmBox Net / KmBox BPro / SendInput"]

        Desktop -->|"VMMDLL / LeechCore 批量读取"| AtkRuntime
        AtkRuntime -->|"进程内存访问"| Game
        Desktop --> Input
    end

    subgraph ServerHost["雷达服务主机"]
        Server["RadarServer.exe<br/>WebSocket + HTTP + 静态资源"]
        Rooms[("进程内房间状态")]
        Server --> Rooms
    end

    Browser["浏览器<br/>web/ 静态前端"]

    Desktop -->|"zlib 压缩 JSON<br/>WebSocket 上行"| Server
    Server -->|"HTML / JS / CSS / 图片"| Browser
    Browser -->|"GET /api/state?room=...<br/>HTTP 轮询"| Server
```

边界约束：

| 边界 | 当前实现 |
|---|---|
| 游戏内存 | 只有桌面端通过 ATK/VMM/LeechCore 读取；服务端和浏览器均无游戏内存访问能力 |
| 桌面端 → 雷达服务端 | 桌面端主动建立 WebSocket，以二进制帧发送压缩后的最新快照 |
| 雷达服务端 → 浏览器 | 服务端保存每个房间的最近状态；浏览器按刷新率拉取 `/api/state` |
| 外部输入 | `AimBot` 通过 `KmBox/` 或 `SendInput` 发出输入，输入设备位于桌面进程外 |
| 配置和资源 | 桌面端读取本地 INI、模型与图片；服务端读取/托管 `web/` 资源；两端没有共享配置文件 |

## 3. 工程与目录边界

`AFG-Cheat-SJZ.sln` 包含两个 C++17、x64、`v143` 工程：

- `AFG-Cheat-SJZ.vcxproj`：桌面客户端，入口为 `main.cpp`。
- `Server/RadarServer.vcxproj`：雷达服务端，入口位于 `Server/RadarServer.cpp`。

两个工程分别编译，没有项目引用或运行时共享状态。协议一致性由两端约定和测试保证，而不是由共享进程内类型保证。

| 路径 | 架构职责 | 主要对外交互 |
|---|---|---|
| `main.cpp`、`main.h` | 参数与后端选择、提权、连接、等待游戏进程、启动和回收线程 | 启动所有桌面线程，进入 `ImGUI_Init` |
| `struct.h` | 配置结构、偏移、共享基础结构和运行开关 | 被采集、绘制和菜单等模块广泛包含 |
| `Memory/` | ATK 后端、VMM/LeechCore 封装、批量读取、链式读取、线程上下文探测 | 对上层提供进程/模块/内存读取能力 |
| `Read/` | 世界与 Actor 枚举、角色/相机/容器采集、坐标解码、捕获、雷达与 CR3 线程 | 生产 `GData` 候选集和最终快照 |
| `Update/` | 游戏对象模型、共享全局 `GData`、锁、状态定义和坐标解码任务编排 | 桌面端模块间的数据中枢 |
| `Draw/` | 从快照做投影与 ESP/地图绘制，同时计算并发布瞄准目标 | 写 `TargetLock`，向 ImGui 提交绘制 |
| `ImguiBase/`、`Menu/` | DX11/Win32/ImGui 生命周期、主渲染循环、配置界面 | 驱动主线程帧循环，读取和修改运行配置 |
| `AimBot/`、`KmBox/` | 消费目标/相机/玩家快照，执行预判、平滑、压枪、扳机及外部输入 | 读取 `TargetLock`、`CamLock`、`PlayerLock`，调用输入后端 |
| `RTModel/` | PhysX 模型、射线线程与可见性计算 | 读取角色快照和相机，向绘制提供可见性结果 |
| `Radar/` | 桌面端 WebSocket 客户端、雷达 DTO、压缩发送、房间号与二维码 | 从 `DrawA/B/C` 组装快照并推给服务端 |
| `Server/` | HTTP/WebSocket 接收、房间状态、鉴权、状态契约转换、静态文件服务 | 面向桌面推送端和浏览器 |
| `web/` | 浏览器端 ES Modules、地图/头像/物品资源 | 消费 `/api/state` 并渲染地图与面板 |
| `Function/` | 配置读写、日志、名称池、武器/物品辅助数据和通用工具 | 横切桌面端多个模块 |
| `Driver/ATKF1/`、`LModes/`、`web/avatars/`、`Physx 4.1/` | ATK 适配说明/脚本、模型、图片与 PhysX 依赖 | 运行时资源和平台适配 |
| `tests/`、`tools/`、`docs/` | 离线验证、辅助工具和工程文档 | 支撑构建与回归 |

当前没有独立的 `core`/`domain` 库。桌面端所有目录直接链接进同一可执行文件，跨模块调用依赖头文件、`extern` 全局变量和约定式锁；这使新增采集字段较快，但也意味着模块边界不是编译器强制的边界。

## 4. 启动、线程与退出模型

### 4.1 启动顺序

1. 解析命令行参数（ATK 模式/设备、`--probe`、日志级别），并与 `Backend.ini` 合并；显式参数优先。
2. 设置日志级别，提升进程权限，选择唯一读取后端 ATK。
3. 加载 ATK 运行库，通过 `VMMDLL_Initialize` 建立连接；L2 模式还负责准备 Npcap。`--probe` 在连接成功后直接退出。
4. 启用调试权限，查找目标进程 PID 与模块基址；未就绪时循环刷新配置并尝试修补 CR3。
5. 初始化键盘状态、屏幕/相机参数、字体和 RTModel，并启动 RTModel 射线线程。
6. 清零退出标志，启动 8 个固定后台线程。
7. 主线程进入 `ImGUI_Init()`，负责 Win32 消息、菜单、`Draw()` 和 DX11 Present。
8. 窗口循环结束后置位 `g_exitRequested`，逐个 `join` 8 个线程，再关闭坐标捕获和 RTModel 射线线程。

### 4.2 执行单元

下表的周期是正常循环的标称节拍；实际执行时间超过周期时会顺延。

| 执行单元 | 源码入口 | 主要工作 | 标称节拍与生命周期 |
|---|---|---|---|
| 主/渲染线程 | `ImguiBase/imguibase.cpp` → `Draw()` | 消息泵、菜单、绘制、目标选择和 Present | 随窗口存在；退出时唤醒工作线程 |
| `GetData` | `Read/Read.cpp` | 枚举世界和 Actor，生成角色/物品/Box/锁/撤离点候选集 | 约 30 Hz；由 `main` 启动并回收 |
| `ScatterData` | `Read/Read.cpp` | 读取角色属性、骨骼、装备、空间状态和本人状态，发布角色快照 | 约 60 Hz；由 `main` 启动并回收 |
| `ScatterCamera` | `Read/Read.cpp` | 批量读取并校验相机与矩阵，失败时保留最近有效值 | 约 120 Hz；由 `main` 启动并回收 |
| `ScatterBoxData` | `Read/Read.cpp` | 读取普通容器和死亡盒内容，发布 Box 快照 | 约 30 Hz；由 `main` 启动并回收 |
| `UpMode` | `Read/Read.cpp` | 随地图状态加载或切换 RTModel 模型 | 约 100 ms 一轮；由 `main` 启动并回收 |
| `AimThread` | `AimBot/AimBot.cpp` | 消费目标、相机和本人状态，执行预判、平滑、压枪、扳机与输入 | 约 1 ms 间隔；由 `main` 启动并回收 |
| 雷达线程 | `Read/Read.cpp` | 读取快照、转换为雷达 DTO、调用 WebSocket 发送 | 基础等待 `10 + 雷达传输延迟` ms；由 `main` 启动并回收 |
| `CR3线程` | `Read/Read.cpp` | 监控并修补页表上下文 | 正常约 5 s、异常分支约 50 ms；由 `main` 启动并回收 |
| RTModel 射线线程 | `RTModel/RTModel.cpp` | 读取快照和相机，计算模型/射线可见性 | 约 2 ms；单独启动和停止 |
| 位置捕获轮询线程 | `Read/PositionCapture.cpp` | 安装捕获、轮询事件、维护组件到玩家和位置的缓存 | 默认不启动；仅 `AFG_POSITION_CAPTURE=1` 且读取触发时懒启动，约 4 ms；退出末尾显式 `Shutdown` |
| 坐标解码协作调度 | `Update/Update.cpp` → `Read/Positions.cpp` | 在单个 OS 线程上以 Fiber 暂停各角色解码，并把同一轮读取合并为 ATK 链式批次 | 随 `ScatterData` 每轮调用创建/回收 Fiber；解码上下文跨轮复用，无持久 worker 线程 |
| 服务端连接线程 | `Server/RadarServer.cpp` | 每个客户端一个线程，处理一次/长连接 HTTP 或 WebSocket | 独立进程；受最大连接数约束 |

源码中保留了部分历史节拍注释：例如 `ScatterData` 注释出现过 120 Hz，实际循环常量为约 60 Hz；`ScatterCamera` 注释出现过 240 Hz，实际常量为约 120 Hz。评估吞吐时应以循环代码为准，而不是注释中的旧上限。

## 5. 核心数据流

### 5.1 ATK 读取链路

```mermaid
flowchart TD
    Args["命令行 / Backend.ini"] --> Select["mem::SelectBackend(ATK)"]
    Select --> Connect["ConnectAtk<br/>SetDeviceSpec / LoadRuntime"]
    Connect --> Init["VMMDLL_Initialize"]
    Init --> Runtime["vmm.dll → leechcore.dll → leechcore_device_atk.dll → ATK.dll"]
    Runtime --> AtkD["ATKd.exe / 本地、QUIC 或 L2 通道"]
    AtkD --> Device["游戏进程内存"]
    Init --> Target["查找 PID 与模块基址"]
    Target --> Workers["启动采集与控制线程"]
```

`Memory/` 是桌面端访问外部内存的统一入口。`AtkChain` 通过现有 LeechCore 句柄组织批量/链式读取，并串行化需要互斥的客户端命令；`AtkThreadXState` 封装线程上下文探测。上层主要调用 `mem::` 接口，不需要直接持有连接对象。

### 5.2 世界枚举 → 中间候选集 → 最终快照

```mermaid
flowchart LR
    GD["GetData<br/>GameData::UpdateData"] --> World["读取 UWorld / ULevel / Actor"]
    World --> Classify["按类型分类"]

    Classify -->|"DataA"| CA["GData::ACharacter<br/>GData::ADeadCharacter"]
    Classify -->|"DataB"| CB["GData::ABox<br/>GData::ADBox"]
    Classify -->|"DrawA"| IA["GData::APickup / ADbug<br/>ACodedLock / AExit"]

    CA --> SD["ScatterData<br/>属性、骨骼、装备、位置、可见性"]
    CB --> SBD["ScatterBoxData<br/>容器与死亡盒"]
    SD --> Decode["DecodeCharacterPositions<br/>单线程 Fiber 协作调度"]
    Decode --> SD

    SD -->|"DrawB"| FB["GData::DrawACharacter<br/>DrawTacticalDead"]
    SBD -->|"DrawC"| FC["GData::DrawABox<br/>GData::DrawADBox"]

    IA --> Consumers["Draw / AimBot / Radar / RTModel"]
    FB --> Consumers
    FC --> Consumers
```

该流程分两阶段：

1. `GetData` 解决“有哪些对象”，主要做世界遍历、类型识别和候选列表刷新。
2. `ScatterData`、`ScatterCamera`、`ScatterBoxData` 解决“对象当前是什么状态”，把候选对象物化为供多个消费者读取的最终快照。

角色坐标不在 `GetData` 中逐对象同步读取，而是在 `ScatterData` 阶段准备为批量任务，交由单线程协作调度器处理：各角色遇到读取点时挂起，调度器汇总同一轮的请求并提交分散链式批次，之后再发布角色快照。调度线程复用解码上下文以保留 ACE 阴影状态和固定模块块，同时每轮清理易变缓存。相机快照与角色快照独立更新，因此它们不是同一帧的强一致事务。

### 5.3 位置获取：本地默认路径与可选捕获快路径

```mermaid
flowchart TD
    Req["ScatterData 准备角色位置任务"] --> Enabled{"AFG_POSITION_CAPTURE=1？"}
    Enabled -->|"否（默认）"| Local["本地位置解码"]
    Enabled -->|"是"| Capture{"ATK 捕获已安装且缓存命中？"}
    Capture -->|"是"| Use["使用组件地址对应的已解密 FVector"]
    Capture -->|"否 / miss / 过期"| Local
    Local --> Plain["明文或 replicated movement 等回退来源"]
    Plain --> End["缓存或边界回退"]
    Use --> Publish["进入角色快照"]
    End --> Publish
```

捕获路径的实现边界位于 `Read/PositionCapture.cpp`：

1. `AFG_POSITION_CAPTURE` 默认关闭；只有值精确为 `1` 时才开启，未设置、空值、`0`、`true` 或带空格的值都保持关闭。该开关在进程内首次读取后固定。
2. 仅在特性已显式开启时，`Positions.cpp` 才查询捕获缓存；首次需要位置时才懒启动捕获线程，因此默认流程不创建该线程。
3. 捕获线程安装短生命周期的 ATK `PROBE_PAIR`，轮询游戏加密向量分发器的事件；当前目标位置依赖特定游戏构建的 RVA。
4. 通过 `PlayerArray → PlayerState → Pawn → Root/MeshComponent` 建立组件到玩家的映射，再按组件地址缓存捕获到的位置。
5. 缓存带 TTL；世界变化时清空运行时缓存。捕获启用后的默认参数为 4 ms 轮询、120 ms TTL、约 1 s 玩家名单刷新，并可由 `AFG_POSITION_CAPTURE_*` 环境变量覆盖。
6. 显式启用后，捕获未安装、不可用、未命中或数据过期时仍继续使用现有 AES-NI/ACE shadow 密钥解码及明文/移动数据回退，不改变上层角色快照结构。

这条路重要地说明：`PositionCapture` 不是默认读取链路，也不是独立的通用读取后端，而是依赖 ATK 能力和当前游戏构建布局的可选加速特性。替换读取后端或更新游戏构建时，必须单独评估这条特性。

### 5.4 相机、本人状态与角色快照

| 快照 | 生产者 | 发布位置 | 主要消费者 |
|---|---|---|---|
| 相机与投影矩阵 | `ScatterCamera` | `GData::ACamera`、`GData::AMatrix` | `Draw`、`AimThread`、`RTModel` 等 |
| 本人状态、武器与弹药 | `ScatterData`，部分辅助逻辑在 `ScatterBoxData` 更新 | `GData::LPlayere`、`LastWeapon*`、`LastBulletSpeed` | `AimThread`、`Draw`、`Menu` |
| 角色快照 | `ScatterData` | `GData::DrawACharacter`、`GData::DrawTacticalDead` | `Draw`、`AimThread` 间接通过目标、`RTModel`、雷达线程 |
| Box 快照 | `ScatterBoxData` | `GData::DrawABox`、`GData::DrawADBox` | `Draw`、雷达线程 |
| 物品、锁与撤离点 | `GetData` | `GData::APickup`、`ADbug`、`ACodedLock`、`AExit` | `Draw`、雷达线程 |

`ScatterCamera` 只发布有限且合理的相机/矩阵；读取失败时沿用上一次有效值，避免瞬时 FOV 或坐标异常造成整帧投影闪烁。角色流程也有最近有效值/缓存策略。

### 5.5 绘制、目标选择与瞄准控制

```mermaid
flowchart LR
    Snap["DrawA/B/C、Cam、Player 快照"] --> Draw["Draw()<br/>主渲染线程"]
    Draw --> Project["投影、可见性、距离和候选计算"]
    Project --> Select["选择瞄准目标 / 扳机目标"]
    Select -->|"写 TargetLock"| Target["GData 外部目标<br/>目标玩家 / 扳机目标玩家"]
    Target --> Aim["AimThread<br/>独立控制线程"]
    Cam["CamLock"] --> Aim
    Player["PlayerLock"] --> Aim
    Aim --> State["预判、平滑、压枪、扳机状态机"]
    State --> Input["KmBox Net / KmBox BPro / SendInput"]
```

这是当前最值得在架构调整时单独识别的控制链：

- `Draw()` 不只是视图，还承担候选评估和目标选择，并把结果写入 `TargetLock`。
- `AimThread` 从 `TargetLock` 取目标，从 `CamLock`/`PlayerLock` 取瞄准所需上下文，再驱动输入设备。
- 因此目标选择频率受渲染线程帧率影响；菜单/绘制逻辑和目标选择在同一个函数、同一个线程中。若更换渲染器、允许禁用绘制或把控制逻辑移到服务，TargetLock 和选择职责必须先拆清。

### 5.6 雷达端到端链路

```mermaid
flowchart LR
    subgraph Desktop
        ReadSnap["雷达线程<br/>读取 DrawA/B/C 快照"] --> DTO["转换为 Player / Item / DeadBox DTO"]
        DTO --> Payload["JSON：Player / Item / DeadBox / map / roomId"]
        Payload --> Zip["zlib 压缩"]
        Zip --> WS["WebSocket 二进制帧"]
    end

    subgraph Server["RadarServer.exe"]
        WS --> Parse["解压、JSON 解析、大小校验"]
        Parse --> Normalize["roomId 归一化"]
        Normalize --> Build["BuildStateFromSnapshot<br/>生成网页状态契约与 sequence"]
        Build --> Room[("g_rooms<br/>按房间保存最新状态")]
    end

    subgraph Browser["浏览器"]
        Poll["ui.js 串行轮询<br/>/api/state?room=..."] --> Seq["按 sequence 去重"]
        Seq --> UI["updateUI → render.js / panels.js"]
    end

    Room -->|"JSON 响应"| Poll
```

关键约定：

- 桌面端发送的是最新状态快照，不传送游戏对象内存或任意命令。未变化的 JSON 会被客户端去重，避免重复帧。
- 服务端将原始数组规范化为统一的 `points` 等字段，并为每个房间维护单调递增的 `sequence`；网页只用更大的序号替换当前状态。
- 浏览器通过轮询拉取，默认刷新率可配置并限制在 1–60 Hz；连接失败时进行退避。服务端不会主动向浏览器推送。
- 房间号、访问令牌、HTTP 鉴权和静态资源路径都在服务端边界处理。修改快照字段时，桌面 DTO、服务端转换、网页状态读取必须同步变更。

## 6. 共享状态、锁与一致性

桌面端的主要跨线程通信对象是 `Update/Update.cpp` 中的全局锁和 `GData`。`GData` 是按用途命名的进程内“快照总线”，不是消息队列，也没有独立内存所有权。

| 锁/状态 | 当前保护对象 | 生产者 | 消费者与约定 |
|---|---|---|---|
| `DataA`（`mutex`） | `GData::ACharacter`、`ADeadCharacter` | `GetData` | `ScatterData` 复制并消费候选角色 |
| `DataB`（`mutex`） | `GData::ABox`、`ADBox` | `GetData` | `ScatterBoxData` 复制并消费候选 Box |
| `DataAA`（`mutex`） | 当前已声明但未见有效读写 | — | 后续清理候选，不应把它当作现有同步机制 |
| `DrawA`（`shared_mutex`） | 物品、调试物品、密码锁、撤离点 | `GetData` | `Draw`、雷达线程等复制读取 |
| `DrawB`（`shared_mutex`） | 角色快照、战术死亡列表 | `ScatterData` | `Draw`、雷达线程、RTModel 等读取 |
| `DrawC`（`shared_mutex`） | 普通 Box、死亡盒快照 | `ScatterBoxData` | `Draw`、雷达线程等读取 |
| `CamLock`（`shared_mutex`） | `GData::ACamera`、`AMatrix` | `ScatterCamera` | `Draw`、`AimThread`、模型与可见性逻辑读取 |
| `GameLock`（`shared_mutex`） | `GData::Game` | `GetData` | 读取世界、关卡与 GameState 信息 |
| `PlayerLock`（`shared_mutex`） | `GData::LPlayere`、当前武器、弹药速度等 | `ScatterData`（含本人状态、开火和后坐力派生字段） | `AimThread`、`Draw`、`Menu`、`ScatterBoxData` 等 |
| `MapLock`（`shared_mutex`） | 地图几何与缩放等非原子字段 | 采集/地图更新路径 | `Draw`、RTModel 等读取 |
| `TargetLock`（`shared_mutex`） | `目标玩家`、`扳机目标玩家` | `Draw()` | `AimThread` 和 `Draw` 自身查询/清理 |

锁之外的模块私有状态：

- `Radar/Radar.cpp` 用互斥量保护 WebSocket 连接、配置和发送；它不把连接对象暴露给采集线程。
- `PositionCapture` 用原子停止/统计字段和内部互斥量维护安装状态、组件映射与位置缓存。
- `Update` 的坐标解码使用 `ScatterData` 调用线程上的 Fiber 协作调度；每个 Fiber 绑定独立复用的解码上下文，调度器负责合并 I/O 和恢复任务，批次结束后统一回收 Fiber。
- `RTModel` 自己保护模型加载状态和可见性结果。
- `RadarServer` 用一把进程级 `g_rooms_mutex` 保护所有房间状态及序号。

一致性边界：

1. 同一锁保护的单组快照可以安全地被复制或替换，但**不同组之间没有跨锁事务**。例如角色、相机、物品分别由不同线程不同频率发布，单次渲染或雷达组装可能读到不同更新代的数据。
2. “最近有效值”通常由生产者维护；快照本身没有统一版本号或有效位协议。除服务端 `sequence` 外，桌面端没有面向所有消费者的全局快照版本。
3. 大多数消费方式是持共享锁复制，再做计算；不要在持锁期间执行投影、模型、网络或输入 I/O。

## 7. 配置、资源与日志边界

| 数据 | 读取/写入位置 | 影响范围 |
|---|---|---|
| `Backend.ini` | `main.cpp` 启动时读取，连接成功后保存 ATK 模式和设备串 | 读取后端连接；必须在采集线程启动前确定 |
| `Config.ini` | `main` 读取日志级别；`Menu` 自动加载功能开关和显示配置；菜单保存时更新 | 日志、绘制、功能和运行开关 |
| `WeaponConfig.ini` | `Menu` 加载和保存 | 瞄准/武器相关参数 |
| `AFG_POSITION_CAPTURE*` 环境变量 | `PositionCapture.cpp` 首次调用时读取 | `AFG_POSITION_CAPTURE=1` 显式开启捕获，其他值默认关闭；其余变量控制轮询、TTL、诊断；进程内固定 |
| 模型与图片 | `LModes/`、`web/avatars/`、`Physx 4.1/`、`web/maps/` 等 | RTModel、桌面菜单、网页渲染 |
| 日志 | 桌面端与 `RadarServer` 共用 `Function/Logger.h`，统一 UTF-8、级别与彩色终端格式 | 各进程内独立，不跨进程汇总 |

配置文件通过临时文件原子替换后提交。命令行显式日志级别优先于 `Config.ini`。`README.md` 中的 `Draw.json` 在当前主流程中未看到对应运行时加载路径，应视为文档/代码待核对项，而不是已确认的运行时依赖。

## 8. 当前架构耦合点与调整风险

以下不是功能缺陷清单，而是会影响后续架构调整的现状：

| 观察 | 当前表现 | 调整时的风险 |
|---|---|---|
| 渲染与控制耦合 | `Draw()` 同时画图、计算候选并写 `TargetLock` | 更换 UI/渲染循环、限制帧率或分离控制服务会改变瞄准行为 |
| 全局快照总线 | `GData` 字段和 `extern` 锁散布于模块，所有权靠约定 | 增加/移动字段容易遗漏锁、清理路径或多个消费者 |
| 多速率快照非原子 | 角色、相机、Box、物品独立发布，没有统一帧号 | 未来若要求严格帧一致，需要引入帧快照或版本化读取，而不是继续拼锁 |
| 后端能力外泄 | 通用 `mem::` 之上存在 ATK 专用的批量链、线程上下文和 `PROBE_PAIR` 捕获路径 | 新增或替换读取后端不能只实现一个简单读写适配器 |
| 线程生命周期不统一 | 8 个主工作线程可 join，RTModel 单独停止，捕获线程懒启动，坐标解码在调用线程内按轮创建 Fiber | 运行中重连、热切换后端或失败重启会受不可重入线程/缓存影响 |
| 游戏构建强绑定 | 偏移、类名特征、投影/坐标解码和捕获分发器位置依赖具体构建 | 游戏更新可能同时触及 `struct.h`、`Read`、`Update` 和捕获模块 |
| 雷达协议跨三端复制 | 桌面 DTO、服务端 `BuildStateFromSnapshot`、网页字段读取分散在三种语言/模块 | 字段变化需要三端同步，缺少集中的版本化 schema |
| 服务端粗粒度锁 | 单次快照转换和 JSON dump 位于 `g_rooms_mutex` 临界区 | 房间数或快照体量增长时，接收和所有房间查询会互相阻塞 |

## 9. 架构改动影响面速查

| 计划改动 | 首要触点 | 需要先明确的边界/不变量 |
|---|---|---|
| 替换或新增读取后端 | `main.cpp`、`Memory/Backend.*`、ATK 实现、`PositionCapture`、坐标回退与相关测试 | 读取能力是否包含 scatter/chain/thread context/capture；初始化与断开语义 |
| 调整游戏数据模型或快照 | `Update/Update.cpp/.h`、`struct.h`、`Read/` 生产者和全部消费者 | 字段所有者、锁、有效值策略、是否要求跨对象帧一致 |
| 重构瞄准/自动控制 | `Draw/Draw.cpp` 目标选择、`AimBot/AimBot.*`、`KmBox/` | 选择与执行分离；目标超时；相机/本人状态版本；输入安全边界 |
| 更换或拆分渲染器 | `ImguiBase/`、`Draw/`、`Menu/` | 先把目标选择从 `Draw()` 抽出，避免控制逻辑随 UI 消失或阻塞 |
| 调整雷达协议/传输 | `Radar/Radar.cpp`、`Read/Read.cpp` 雷达线程、`Server/RadarServer.cpp`、`web/js/ui.js` 与渲染模块 | 版本字段、房间与鉴权、二进制格式、序号和空状态语义 |
| 服务端扩容或持久化 | `Server/RadarServer.cpp` 的房间状态和连接模型 | 从进程内最新快照迁移到共享存储/多实例时，sequence 与房间归属如何处理 |
| 重做配置与启动流程 | `main.cpp`、`Menu/`、`Function/ConfigFile.*`、`BackendConfig.*` | 配置分组、优先级、热重载范围及哪些设置仅在启动时生效 |

## 10. 关键源码索引

下列行号对应本文基线提交 `0dbd354`，之后的改动可能使其漂移：

- 桌面入口与线程启动/回收：`main.cpp:347-602`
- 共享状态与锁定义：`Update/Update.cpp:378-440`
- 世界枚举/角色/Box/相机/雷达/CR3 线程：`Read/Read.cpp:312`、`1083`、`2144`、`2388`、`2527`、`2625`
- 坐标解码协作调度入口：`Update/Update.cpp` 的 `DecodeCharacterPositions`、`Read/Positions.cpp` 的 `RunCooperativePositionDecode`
- 位置捕获配置与读路径：`Read/PositionCapture.cpp:68`、`1185`、`1200`、`1313`
- 位置回退入口：`Read/Positions.cpp:1156`
- 绘制入口与目标写回：`Draw/Draw.cpp:844`、`2037-2215`
- 瞄准线程与目标快照：`AimBot/AimBot.cpp:17`、`601`
- 雷达客户端发送：`Radar/Radar.cpp:148-214`
- 服务端状态转换与房间存储：`Server/RadarServer.cpp:795`、`962`
- 服务端连接与监听：`Server/RadarServer.cpp:1107`、`1206`、`1311`
- 网页轮询与状态更新：`web/js/ui.js:239`、`298`、`574`

相关专项文档：[项目结构](PROJECT_STRUCTURE.md)、[读取后端](BACKENDS.md)、[构建环境](BUILD_ENV.md)、[日志系统](LOGGING.md)、[雷达房间协议](SERVER_RADAR_ROOM.md)。
