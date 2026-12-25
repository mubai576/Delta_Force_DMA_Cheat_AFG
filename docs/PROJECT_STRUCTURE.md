# 项目结构说明

## 1. 概览

本项目是 Visual Studio（`v143` / C++17 / x64）构建的 Windows 控制台 + DirectX 11 覆盖层工程，目标进程为 `DeltaForceClient-Win64-Shipping.exe`。内存读取支持四条后端，启动时选择一次：

| 后端 | 启动参数 | 默认 | 说明 |
|---|---|---|---|
| **SjzCoord** | `--backend sjz` | **是** | 本地 `\\.\SJZCoordLab`（1203 `CL_*` 协议）优先，回退 `\\.\SJZCoordMemory`（`COORD_*` 协议） |
| IntelLocal | `--backend local` | 否 | 本地 vt_hook 驱动 `\\.\KtCtlBroker`（`0x22E000` / `VT_HOOK_*`） |
| DMA | `--backend dma` | 否 | `leechcore.dll` + `vmm.dll`（MemProcFS，延迟加载） |
| ATKF1 | `--backend atkf1` | 否 | 本地 ATKF1 驱动，经 `leechcore_device_atkf1.dll` + `atkf1.dll` + `atkf1d.exe` 接入 VMM；可用 `--atkf1-device` 指定 QUIC 设备 |

未传 `--backend` 且 `Backend.ini` 未配置时显示交互菜单，默认第 3 项为 SjzCoord；`--probe` 只做设备/协议探测后退出。后端细节见 [BACKENDS.md](BACKENDS.md)。

## 2. 目录与文件总览

```text
项目根目录/
├── main.cpp / main.h              # 入口：提权、后端选择、初始化、启动工作线程并 join
├── struct.h                       # 全局数据结构、配置结构、SafeString、Offset 偏移表
├── *.sln / *.vcxproj / *.filters  # VS 工程（v143, C++17, Release|x64 与 Debug|x64）
├── Memory/                        # 读取层
│   ├── Mem.h / Mem.cpp            # DMA（VMMDLL / LeechCore）封装 + 本地转发
│   ├── Backend.h / Backend.cpp    # 后端选择与本地 scatter 注册表（shared_mutex）
│   ├── Atkf1Backend.*             # ATKF1 LeechCore 设备串与 VMM 初始化（atkf1 / QUIC）
│   ├── Atkf1Chain.*               # ATKF1 链式读取与客户端命令串行化
│   ├── Atkf1ThreadXState.*        # ATKF1 线程状态探测请求与解析
│   ├── BackendConfig.*            # Backend.ini 解析（Backend / Atkf1Device）
│   ├── IntelLocalClient.*         # vt_hook 客户端
│   ├── IntelLocalProtocol.h       # vt_hook 线协议（0x10130 请求结构）
│   ├── SjzCoordClient.*           # SJZCoordLab / SJZCoordMemory 客户端（shared_mutex 并发读）
│   ├── coordlab_protocol.h        # 1203 CL_* 协议结构
│   ├── LocalScatter.hpp           # 本地 scatter 批次
│   ├── ExactReader.hpp            # 完整读取与逐页转换
│   ├── MemIO.*                    # DTB / 进程映射
│   └── libs/                      # vmmdll / leechcore 头文件与库
├── Read/                          # 采集线程与坐标解析
│   ├── Read.h / Read.cpp          # GetData / ScatterData / ScatterCamera / ScatterBoxData / UpMode / 地图线程 / CR3 线程
│   ├── Coordinates.* / CoordinateReader.hpp / CoordShadowProbe.hpp
│   └── Coord1203/                 # 1203 坐标解析核心（decoder / key / shadow / offsets / 类型与槽表）
├── Update/                        # 游戏对象模型与状态更新（GameData、GActor、Character、Pickup、Box 等）
├── AimBot/                        # 目标筛选、弹道预测与输入控制线程
├── Draw/                          # ImGui 2D/3D 绘制与玩家护甲展示
├── Menu/                          # ImGui 配置菜单
├── ImguiBase/                     # DX11 设备、窗口、字体/纹理初始化
├── RTModel/                       # PhysX 4.1 场景/模型与射线可见性线程
├── Radar/                         # 外部地图数据推送与二维码
├── KmBox/                         # KmBox 串口 / 网络输入设备封装
├── Function/                      # 投影、FName 名称池、配置读写、日志、物品/武器字典
├── UE4Math/                       # 向量/矩阵/四元数/旋转/变换数学库
├── Imgui/                         # 内置 ImGui、DX11/Win32 后端与界面资源
├── Json/                          # JSON 工具（cJSON / CJsonObject）
├── avatars/                       # 角色头像资源（Hero ID 对应 PNG）
├── LModes/                        # 地图模型数据
├── Driver/IntelLocal/             # vt_hook 桥接驱动源码与构建脚本
├── Driver/ATKF1/                  # ATKF1 适配说明与运行库同步脚本
├── tools/                         # 构建与坐标解析工具脚本
├── tests/                         # 单元/回归测试与运行脚本
├── docs/                          # 项目文档
└── x64/                           # 本地构建输出（忽略）
```

## 3. 线程模型与并发

工作线程在 `main.cpp` 中创建，`ImGUI_Init()` 返回后设置 `g_exitRequested = true` 并逐个 `join()`。

| 线程 | 职责 |
|---|---|
| `GetData` | 30 Hz 遍历 `UWorld` / `ULevels[0]` Actor 数组，按类名分类角色、物资、容器、密码锁、撤离点 |
| `ScatterData` | 60 Hz 批量读取角色属性、骨骼、血量、装备与武器，发布 `DrawACharacter` 快照 |
| `ScatterCamera` | 高频刷新 `GData::ACamera` / `GData::AMatrix`（`CamLock` 独占写） |
| `ScatterBoxData` | 30 Hz 读取容器/死亡盒物品并更新 `GData::LPlayere`（`PlayerLock` 独占写） |
| `UpMode` | 按地图状态加载/卸载 RTModel |
| `AimThread` | 目标筛选、弹道预判、输入控制与触发状态机 |
| 地图线程 | 向外部地图服务推送数据 |
| `CR3线程` | DMA 物理模式下的 CR3 维护；本地后端直接返回 |
| RTModel 射线线程 | 模型可见性与射线检测，退出时由 `RTModel::StopRayThread()` 回收 |

共享状态保护：

- `CamLock`（`std::shared_mutex`）：`GData::ACamera` / `GData::AMatrix`；Draw、AimBot、RTModel、Read 均持共享锁取快照。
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
- 第三方库：`vmm.lib` / `leechcore.lib`（DMA 延迟加载）、`freetype.lib`、`qrencode.lib`、`libz.lib`、PhysX 4.1 五个 lib。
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

- `tests/LoggerTests.cpp` / `LoggerTestPeer.cpp`：日志级别、跨编译单元共享设置、解析、过滤/路由、长消息和单行格式、OFF、8 线程 800 条并发输出，运行 `pwsh -NoProfile -File .\tests\RunLoggerTests.ps1`。
- `tests/IntelLocalClientTests.cpp`：vt_hook 协议 mock 测试（握手、绑定/PID 复用、单读、>64 KiB 拆分、批量打包、部分失败、回退、短读清零、1024 项上限、模块基址、未绑定拒绝），已用 MSVC `/W4 /WX` 编译运行通过。
- `tests/IntelLocalBackendTests.c`：active / init-failure / inactive / zero-cpus / thread-failure / vendor / irql 七个生命周期场景。
- `tests/Atkf1BackendTests.cpp`：ATKF1 LeechCore 设备串校验、默认值、VMM 启动参数与失败保留旧值测试。
- `tests/Atkf1ChainTests.cpp`、`Atkf1ThreadXStateTests.cpp`：ATKF1 链式读取与线程状态探测请求/解析测试。
- `tests/BackendConfigTests.cpp`：`Backend.ini` 解析、默认值、非法值与覆盖优先级测试。
- `tests/LocalScatterTests.cpp`、`NamePoolTests.cpp`、`ExactReaderTests.cpp`、`CoordinateReaderTests.cpp`、`DeadBodyTypeTests.cpp`、`PlayerArmorDisplayTests.cpp`、`PlayerArmorImGuiTests.cpp`：本地 scatter、名称池、完整读取、坐标解析、尸体类型与护甲显示测试。
- 运行脚本为 `tests/Run*.ps1`；部分脚本默认 `clang++`，不存在时自动回退到 MSVC `/W4 /WX`。

## 6. 日志

通用日志入口为 `Function/Logger.h`，默认 `INFO`，可在“设置 → 日志输出 → 日志输出级别”中即时切换，并随“保存全部配置”写入 `Config.ini` 的 `LogLevel` 项。启动时显式 `--log-level trace|debug|info|warn|error|fatal|off` 优先，否则沿用保存值；运行中切换或点击“重新加载配置”可主动修改当前级别。

周期统计使用 DEBUG，逐对象/逐点详情使用 TRACE，正常生命周期使用 INFO，异常按 WARN / ERROR / FATAL 分类。统一输出时间、级别和模块，多线程记录整行输出；CLI 帮助和交互提示不受日志级别影响。迁移范围、仍未接入的直接输出及用法见 [LOGGING.md](LOGGING.md)。
