# 项目结构说明

> 当前架构基线（线程时序、端到端数据流、锁所有权与后续调整触点）见 [ARCHITECTURE.md](ARCHITECTURE.md)。本文保留目录与实现结构细节。
>
> 已落地的 R1–R3 重构切片、当前相机数据流和待验收项见 [REFACTOR_STATUS.md](REFACTOR_STATUS.md)。

## 1. 概览

本项目是 Visual Studio（`v143` / C++17 / x64）构建的 Windows 控制台 + DirectX 11 覆盖层工程，目标进程为 `DeltaForceClient-Win64-Shipping.exe`。内存读取仅支持 ATK 后端，提供三种连接模式：

| 模式 | 菜单/参数 | 默认 | 说明 |
|---|---|---|---|
| ATK 本地 | `1` / `--backend local` | 是（无配置时） | 命名管道 `\\.\pipe\ATK_Control_v1`，设备串 `atk` |
| ATK QUIC | `2` / `--backend quic` | 否 | 远程 `ATKd.exe`，设备串 `atk://quic=HOST:PORT[,...]` |
| ATK L2 | `3` / `--backend l2` | 否 | 以太网/Npcap，设备串 `atk://l2=<auto\|MAC>,backend=npcap[,...]` |

ATK 经 `leechcore_device_atk.dll` + `ATK.dll` + `ATKd.exe` 接入 VMM。旧 `--backend atkf1` / `--atkf1-device` 兼容；`SjzCoord`、`IntelLocal`、`DMA` 后端已移除。没有可用配置时显示三模式交互菜单；已有 `Backend.ini` 配置会先尝试直接连接，失败则回到选择页面；连接成功后自动保存配置。`--probe` 只做设备探测后退出。后端细节见 [BACKENDS.md](BACKENDS.md)。

## 2. 调用关系和目录

解决方案包含两个独立的 C++ 可执行工程。桌面程序和服务端通过网络交换数据，网页由浏览器加载。下图中的实线表示调用或启动，虚线标出共享数据、文件和网络边界。

```mermaid
flowchart TD
    Main[main.cpp] --> Log[Function / LoggerConfig 与 Logger]
    Main --> Workers[后台工作线程]
    Main --> Model[RTModel / PhysX]
    Main --> Window[ImguiBase / ImGUI_Init]
    Window --> Menu[Menu / Menu]
    Menu --> Pages[MenuPages / MenuWidgets / MenuTheme]
    Menu --> Draw[Draw / Draw]
    Menu --> Config[Function / 配置读写]
    Pages --> Config
    Pages --> Log
    Config -.-> Ini[(本地 INI)]
    Config --> Log
    Log -.-> Ini
    Workers --> Reader[Read]
    Workers --> Control[AimBot / KmBox]
    Reader --> IO[Memory / 外部设备接口]
    Reader -.-> Shared[(Update / GData 及快照)]
    Model -.-> Shared
    Control -.-> Shared
    Draw -.-> Shared
    Reader --> Radar[Radar]
    Pages --> Radar
    Radar -. WebSocket .-> Server[Server / HandleClient]
    Server --> Rooms[(服务端内存中的房间状态)]
    Server --> Static[静态文件处理]
    Browser[web / ui.js] -. HTTP .-> Server
    Browser --> View[render.js / panels.js]
```

### 从入口定位调用方

| 入口与文件 | 调用与数据归属 |
|---|---|
| [桌面入口](../main.cpp) | `main` 解析启动选项，设置日志级别，初始化运行环境和观测运行时，启动模型线程、相机 Pipeline 及其余工作线程，主线程进入 `ImGUI_Init`。正常返回时置位 `g_exitRequested`、逐个 `join`，再停止模型线程并清除观测运行时。 |
| [窗口循环](../ImguiBase/imguibase.cpp) 与 [菜单](../Menu/Menu.cpp) | Win32 消息泵处理退出和窗口大小。`ImGUI_Init` 每帧调用 `Menu`，首次进入 `AutoLoadConfigs` 时载入配置。菜单展开时 `RenderMenuWindow` 分发到五个页面。`RenderWatermark` 和 `Draw` 位于该分支之外，随后 ImGui 提交绘制数据给 DX11。 |
| [配置页面](../Menu/MenuPages.cpp) 与 [通用工具](../Function/Function.cpp) | 侧栏和系统页共用 `SaveAllConfigs`，依次调用 `SaveConfig` 和 `SaveWeaponConfig`。每个文件通过 `config_file::PendingFile` 单独提交。系统页 `ReloadAllConfigs` 通过 `LoadSelectedConfig` 和 `LoadWeaponConfig` 读取两个 INI 文件。启动时显式日志选项优先，手动重载经 `LoggerConfig.h` 恢复已保存的日志级别。 |
| [日志](../Function/Logger.h) | `LOG_* → APP_LOG_AT → Log → Write`。`Message::Append` 可分段组装消息后直接调用 `Write`。各编译单元共享原子最低级别和一把输出锁。服务端独立使用标准输出流。 |
| [共享定义](../struct.h) 与 [状态定义](../Update/Update.cpp) | `struct.h` 引入 UE4Math 类型。Update 定义共享状态、退出标志和锁。Read、Draw、RTModel 和控制模块通过这些状态交互。Memory 对接外部环境，Driver 目录独立于两个应用工程。RTModel 使用 PhysX、LModes，KmBox 封装外设接口。 |
| [桌面网络模块](../Radar/Radar.cpp) | MenuPages 管理连接设置及二维码，Read 中的后台任务调用 Radar，房间和令牌格式约定在 `Radar/RoomId.h`。桌面与服务端均引用 nlohmann/json 和 zlib。`Json/`、`Radar/Json/` 下的旧实现未作为源文件加入这两个工程。 |
| [独立服务端](../Server/RadarServer.cpp) | `main → RunServer → AcceptLoop → HandleClient`。HTTP 分派到 `HandleHttpRequest`，静态文件取自网页目录，API 查询由 `g_rooms_mutex` 保护的内存状态。WebSocket 分支校验请求并调用 `StoreSnapshot`。退出时监听线程唤醒阻塞连接，等待各处理线程清理套接字。 |
| [网页入口](../web/radar.js) 与 [界面控制](../web/js/ui.js) | `index.html → radar.js → boot` 加载资源、绑定事件、读取本地界面设置并启动 `poll`。响应写入 `state.js` 的 `app`，`updateUI` 调用画布与侧栏。`logic.js` 计算派生值，`assets.js`、`constants.js` 和 `dom.js` 提供资源、常量和节点。 |

### 编译依赖

`Function.h → Read.h → Update.h → Function.h` 与 `struct.h ↔ ImguiBase/imguibase.h` 是头文件包含环。上表按实际函数调用和共享对象归属定位。构建时，以 [桌面工程](../AFG-Cheat-SJZ.vcxproj) 和 [服务端工程](../Server/RadarServer.vcxproj) 的 `ClCompile` 条目为准。服务端工程的 `CopyRadarServerRuntime` 负责复制网页资源及 zlib 动态库。

### 目录与文件总览

```text
项目根目录/
├── main.cpp / main.h              # 入口：提权、后端选择、初始化、启动工作线程并 join
├── struct.h                       # 全局数据结构、配置结构、SafeString、Offset 偏移表
├── *.sln / *.vcxproj / *.filters  # VS 工程（v143, C++17, Release|x64 与 Debug|x64）
├── Core/                          # 会话、世界 Epoch、实体和版本等基础值类型
├── Data/                          # 不可变观测流、只读 View、统一存储与独立控制面
├── Platform/Memory/               # 后端无关 MemorySession/ReadPlan 契约与 ATK 适配器
├── Game/                          # 后端无关读取器；R3 已包含 CameraReader
├── Acquisition/                   # 观测采集 Pipeline；R3 已包含 CameraPipeline
├── App/                           # 运行时装配、观测运行时和只读兼容访问层
├── Memory/                        # 读取层
│   ├── Mem.h / Mem.cpp            # VMMDLL / LeechCore 内存访问封装
│   ├── Backend.h / Backend.cpp    # 唯一 ATK 后端选择与兼容封装
│   ├── AtkBackend.*               # ATK LeechCore 设备串、模式分类与 VMM 初始化（local / QUIC / L2-Npcap）
│   ├── AtkChain.*                 # ATK 链式读取（父子扇出）与客户端命令串行化
│   ├── AtkThreadXState.*          # ATK 线程状态探测请求与解析
│   ├── BackendConfig.*            # Backend.ini 解析/保存（AtkMode / AtkLocal / AtkQuic / AtkL2 / AtkDevice）
│   ├── ExactReader.hpp            # 完整读取与逐页转换
│   ├── MemIO.*                    # DTB / 进程映射
│   └── libs/                      # vmmdll / leechcore 头文件与库
├── Read/                          # 采集线程与坐标解析
│   ├── Read.h / Read.cpp          # GetData / ScatterData / ScatterBoxData / UpMode / 地图线程 / CR3 线程
│   ├── Coordinates.* / CoordinateReader.hpp
│   └── Coord1203/                 # 1203 坐标解析核心（decoder / key / shadow / offsets / 类型与槽表）
├── Update/                        # 游戏对象模型与状态更新（GameData、GActor、Character、Pickup、Box 等）
├── AimBot/                        # 目标筛选、弹道预测与输入控制线程
├── Draw/                          # ImGui 2D/3D 绘制与玩家护甲展示
├── Menu/                          # ImGui 配置菜单
├── ImguiBase/                     # DX11 设备、窗口、字体/纹理初始化
├── RTModel/                       # PhysX 4.1 场景/模型与射线可见性线程
├── Radar/                         # 外部地图数据推送与二维码
├── Server/                        # 独立 HTTP 和 WebSocket 服务端工程
├── web/                           # 浏览器入口、ES 模块、样式和静态资源
├── KmBox/                         # KmBox 串口 / 网络输入设备封装
├── Function/                      # 投影、FName 名称池、配置读写、日志、物品/武器字典
├── UE4Math/                       # 向量/矩阵/四元数/旋转/变换数学库
├── Imgui/                         # 内置 ImGui、DX11/Win32 后端与界面资源
├── Json/                          # JSON 工具（cJSON / CJsonObject）
├── avatars/                       # 角色头像资源（Hero ID 对应 PNG）
├── LModes/                        # 地图模型数据
├── Driver/ATKF1/                  # ATK 适配说明与运行库同步脚本
├── tools/                         # 构建与坐标解析工具脚本
├── tests/                         # 单元/回归测试与运行脚本
├── docs/                          # 项目文档
└── x64/                           # 本地构建输出（忽略）
```

## 3. 线程模型与并发

退出热键在窗口线程投递 `WM_QUIT`，窗口关闭和热键退出共用清理路径。`MenuPages::Shutdown` 在 ImGui 和 DX11 释放前等待手动加载任务完成，清理二维码纹理。`ImGUI_Init()` 返回后，`main.cpp` 设置 `g_exitRequested = true`，回收后台工作线程和模型线程。

| 线程 | 职责 |
|---|---|
| `GetData` | 30 Hz 遍历 `UWorld` / `ULevels[0]` Actor 数组，按类名分类角色、物资、容器、密码锁、撤离点 |
| `ScatterData` | 60 Hz 批量读取角色属性、骨骼、血量、装备与武器，发布 `DrawACharacter` 快照 |
| 相机 Pipeline | `Game.Readers.CameraReader` 经 `MemorySession` 批量读取，`Acquisition.CameraPipeline` 向 `ObservationStore` 发布 `CameraState`；失败时保留同 Epoch 最近有效值 |
| `ScatterBoxData` | 30 Hz 读取容器/死亡盒物品并更新 `GData::LPlayere`（`PlayerLock` 独占写） |
| `UpMode` | 按地图状态加载/卸载 RTModel |
| `AimThread` | 目标筛选、弹道预判、输入控制与触发状态机 |
| 地图线程 | 向外部地图服务推送数据 |
| `CR3线程` | VMM/ATK 物理模式下的 CR3 维护 |
| RTModel 射线线程 | 模型可见性与射线检测，退出时由 `RTModel::StopRayThread()` 回收 |

共享状态保护：

- 相机观测：`App.ObservationRuntime` 持有 `ObservationStore`；消费者通过 `ObservationView` 取得同一修订的载荷，不再读取 `GData` 或 `CamLock`。旧的 `FCameraCacheEntry` / `MatrixPrt` 仅作为原始地址输入。
- `GameLock`：`GData::Game` 整结构发布/读取。
- `PlayerLock`：`GData::LPlayere`、`LastWeaponID`、`LastWeaponGUID`、`LastBulletSpeed`。
- `MapLock`：`Map::Map`、`s_WC`、`s_WE`、`s_BigScale`、`s_PlayerUV`、`CurrentScale` 等地图几何；`Map::MapObj` / `Map::MiniMapObj` / `Map::DrawMap` 使用 `std::atomic`。
- `开关.当前地图` 为 `SafeString`（内部 `shared_mutex`），可安全跨线程读写；其余菜单字段以主线程/采集线程并发读写为主。
- 模型可见性快照与目标状态通过独立互斥锁或值快照传递，避免跨线程持有动态成员引用。

采集侧要点：

- `GetData` 的 CurrentBuild 路径与旧路径共享 `s_fnameCache`，世界切换（`Uworld` 变化）时清理。
- `g_healthCache` / `g_aliveCache` / `g_deathCache` 带互斥保护，世界变化时清空，超 8192 条自动清理。
- 新手/旧版地图、HUD、CharacterMovement 偏移集中在 `Offset` 表命名成员（`HudManager`、`MapWorldCenter`、`CharacterMovementLocation` 等），避免散落硬编码。
- `ScatterData` / `ScatterBoxData` 仅在 `开启靶场 && 开启大战场` 时跳过物资/盒子扫描（等价于非靶场且非大战场才执行）。
- 坐标解析支持 1203 链式密钥、快照元数据校验、骨骼网格解码与名称池扫描；失败时保留上次有效值或等待下一轮重试。

## 4. 构建与依赖

- 工具集 `v143`、C++17、x64；`Release|x64` 与 `Debug|x64` 的 `IncludePath` / `LibraryPath` 引用 `$(SolutionDir)..\deps\vcpkg\installed\x64-windows`、`Imgui\libs\freetype` 与 `Physx 4.1\include` / `Physx 4.1\lib\release`。
- 第三方库：`vmm.lib` / `leechcore.lib`（ATK 经 VMM 接入时使用）、`freetype.lib`、`qrencode.lib`、`libz.lib`、PhysX 4.1 五个 lib。
- `Release|x64` 使用 `Level3` 警告、`SDLCheck`、默认 `/GS`；`Debug|x64` 同步依赖目录与运行库设置，使用 `NDEBUG`、`MultiThreadedDLL` 与 `_ITERATOR_DEBUG_LEVEL=0` 对齐当前提供的 Release/MD 版 PhysX 库。
- 完整环境准备与依赖说明见 [BUILD_ENV.md](BUILD_ENV.md)。

构建命令：

```powershell
$msbuild = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe"
$sln = (Get-ChildItem -File *.sln | Select-Object -First 1).FullName
& $msbuild $sln -p:Configuration=Release -p:Platform=x64 -m
```

若 `x64\Release\*.exe` 正在运行会锁定输出，可加 `-p:OutDir=<dir>\ -p:IntDir=<objdir>\` 输出到临时目录验证编译；`Debug|x64` 同理（`-p:Configuration=Debug`）。

## 5. 测试

- `tests/RunConfigFileTests.ps1` 验证配置解析、定长数组、旧编码、临时文件清理及替换失败时保留旧文件。
- `tests/RunRadarRoomTests.ps1`、`tests/RunRadarServerTests.ps1` 验证房间规则、服务端集成、HTTP 请求头边界和静态文件 GET 与 HEAD。`node tests/WebConfigTests.mjs` 通过模拟浏览器接口检查设置回退与请求鉴权。
- `tests/LoggerTests.cpp` / `LoggerTestPeer.cpp`：日志级别、跨编译单元共享设置、解析、过滤/路由、长消息和单行格式、OFF、8 线程 800 条并发输出，运行 `pwsh -NoProfile -File .\tests\RunLoggerTests.ps1`。
- `tests/AtkBackendTests.cpp`：ATK LeechCore 设备串（本地管道、QUIC、L2-Npcap）、模式分类、默认值、VMM 启动参数与失败保留旧值测试。
- `tests/AtkChainTests.cpp`、`AtkThreadXStateTests.cpp`：ATK 父子链式读取（`ParentIndex`、零长度父项、`PARENT_FAILED`）与线程状态探测请求/解析测试。
- `tests/BackendConfigTests.cpp`：`Backend.ini` 新/旧键解析、模式校验、非法值、保存与回读测试。
- `tests/NamePoolTests.cpp`、`ExactReaderTests.cpp`、`CoordinateReaderTests.cpp`、`DeadBodyTypeTests.cpp`、`PlayerArmorDisplayTests.cpp`、`PlayerArmorImGuiTests.cpp`：名称池、完整读取、坐标解析、尸体类型与护甲显示测试。
- 运行脚本为 `tests/Run*.ps1`；部分脚本默认 `clang++`，不存在时自动回退到 MSVC `/W4 /WX`。

## 6. 日志

通用日志入口为 `Function/Logger.h`，默认 `INFO`，可在“设置 → 日志输出 → 日志输出级别”中即时切换，并随“保存全部配置”写入 `Config.ini` 的 `LogLevel` 项。启动时显式 `--log-level trace|debug|info|warn|error|fatal|off` 优先，否则沿用保存值；运行中切换或点击“重新加载配置”可主动修改当前级别。

周期统计使用 DEBUG，逐对象/逐点详情使用 TRACE，正常生命周期使用 INFO，异常按 WARN / ERROR / FATAL 分类。统一输出时间、级别和模块，多线程记录整行输出；CLI 帮助和交互提示不受日志级别影响。迁移范围、仍未接入的直接输出及用法见 [LOGGING.md](LOGGING.md)。
