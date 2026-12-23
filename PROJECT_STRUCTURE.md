# Delta_Force_DMA_Cheat_AFG 项目结构说明

## 1. 项目概览

`Delta_Force_DMA_Cheat_AFG` 是 Visual Studio（`v143` / C++17 / x64）构建的 Windows 控制台 + DirectX 11 Overlay 工程（[AFG-Cheat-SJZ.sln](AFG-Cheat-SJZ.sln) / [AFG-Cheat-SJZ.vcxproj](AFG-Cheat-SJZ.vcxproj)）。目标进程为 `DeltaForceClient-Win64-Shipping.exe`。内存读取支持四条后端，启动时一次性选择：

| 后端 | 启动参数 | 默认 | 说明 |
|---|---|---|---|
| **SjzCoord** | `--backend sjz` | **是** | 本地 `\\.\SJZCoordLab`（1203 `CL_*` 协议，优先）或旧 `\\.\SJZCoordMemory`（`COORD_*`） |
| IntelLocal | `--backend local` | 否 | 本地 vt_hook 驱动 `\\.\KtCtlBroker`（`0x22E000` / `VT_HOOK_*`） |
| DMA | `--backend dma` | 否 | `leechcore.dll` + `vmm.dll`（MemProcFS，延迟加载） |
| ATKF1 | `--backend atkf1` | 否 | 本地 ATKF1 驱动，经 `leechcore_device_atkf1.dll` + `atkf1.dll` + `atkf1d.exe` 接入 VMM；可用 `--atkf1-device` 指定 QUIC 设备串 |

不传参数时显示交互菜单，默认选中 SjzCoord；`--probe` 只做设备/协议探测后退出。后端细节见 [INTEL_LOCAL_BACKEND.md](INTEL_LOCAL_BACKEND.md)。

## 2. 目录与文件总览

```text
Delta_Force_DMA_Cheat_AFG/
├── main.cpp / main.h              # 入口：提权、后端选择、初始化、启动工作线程并 join
├── struct.h                       # 全局数据结构、配置结构、SafeString、Offset 偏移表
├── AFG-Cheat-SJZ.sln / .vcxproj   # VS 工程（v143, C++17, Release|x64 与 Debug|x64）
├── Memory/                        # 读取层
│   ├── Mem.h / Mem.cpp            # DMA（VMMDLL / LeechCore）封装 + 本地转发
│   ├── Backend.h / Backend.cpp    # 后端选择与本地 scatter 注册表（shared_mutex）
│   ├── Atkf1Backend.*             # ATKF1 LeechCore 设备串与 VMM 初始化（atkf1 / QUIC）
│   ├── BackendConfig.*            # Backend.ini 解析（Backend / Atkf1Device）
│   ├── IntelLocalClient.*         # vt_hook 客户端
│   ├── IntelLocalProtocol.h       # vt_hook 线协议（0x10130 请求结构）
│   ├── SjzCoordClient.*           # SJZCoordLab / SJZCoordMemory 客户端（shared_mutex 并发读）
│   ├── coordlab_protocol.h        # 1203 CL_* 协议结构
│   ├── LocalScatter.hpp           # 本地 scatter 批次
│   ├── MemIO.*                    # DTB / 进程映射
│   └── libs/                      # vmmdll / leechcore 头与 lib
├── Read/                          # 采集线程与坐标解密
│   ├── Read.h / Read.cpp          # GetData / ScatterData / ScatterCamera / ScatterBoxData / UpMode / 雷达线程 / CR3线程
│   ├── Coordinates.* / CoordinateReader.hpp
│   └── Coord1203/                 # 1203 坐标解密核心（decoder / key / shadow / offsets）
├── Update/                        # 游戏对象模型与状态更新（GameData、GActor、Character、Pickup、Box 等）
├── AimBot/                        # 预判与鼠标控制线程
├── Draw/                          # ImGui 2D/3D 绘制
├── Menu/                          # ImGui 配置菜单
├── ImguiBase/                     # DX11 设备、窗口、字体/纹理
├── RTModel/                       # PhysX 4.1 离线/在线模型与射线可见性线程
├── Radar/                         # 外部雷达推送与二维码
├── KmBox/                         # KmBox 串口 / 网络外设
├── Function/                      # 投影、FName 缓存、配置读写、物资/武器字典
├── UE4Math/                       # 向量/旋转/矩阵/变换数学库
├── Driver/IntelLocal/             # vt_hook 线协议驱动桥接源码 + 后端生命周期
├── Driver/ATKF1/                  # ATKF1 适配说明与运行库同步脚本
└── tests/                         # IntelLocalClient / LocalScatter / Backend / Atkf1Backend / CoordinateReader 等测试
```

## 3. 线程模型与并发

工作线程在 `main.cpp` 中创建，`ImGUI_Init()` 返回后设置 `g_exitRequested = true` 并逐个 `join()`：

| 线程 | 职责 |
|---|---|
| `GetData` | 30 Hz 遍历 `UWorld` / `ULevels[0]` Actor 数组，按类名分类角色、物资、容器、密码锁、撤离点 |
| `ScatterData` | 60 Hz 批量读取角色属性、骨骼、血量、装备与武器，发布 `DrawACharacter` 快照 |
| `ScatterCamera` | 高频率刷新 `GData::ACamera` / `GData::AMatrix`（`CamLock` 独占写） |
| `ScatterBoxData` | 30 Hz 读取容器/死亡盒物品并更新 `GData::LPlayere`（`PlayerLock` 独占写） |
| `UpMode` | 按地图状态加载/卸载 RTModel |
| `AimThread` | 目标筛选、弹道预判、鼠标输出 |
| `雷达线程` | 向外部雷达服务推送数据 |
| `CR3线程` | DMA 物理模式下的 CR3 维护；本地后端直接返回 |

共享状态保护：

- `CamLock`（`std::shared_mutex`）：`GData::ACamera` / `GData::AMatrix`；Draw、AimBot、RTModel、Read 均持共享锁取快照。
- `GameLock`：`GData::Game` 整结构发布/读取。
- `PlayerLock`：`GData::LPlayere`、`LastWeaponID`、`LastWeaponGUID`、`LastBulletSpeed`。
- `MapLock`：`Map::Map`、`s_WC`、`s_WE`、`s_BigScale`、`s_PlayerUV`、`CurrentScale` 等地图几何；`Map::MapObj` / `Map::MiniMapObj` / `Map::DrawMap` 使用 `std::atomic`。
- `开关.当前地图` 为 `SafeString`（内部 `shared_mutex`），可安全跨线程读写；其余菜单字段以主线程/采集线程并发读写为主。

采集性能要点：

- 已移除热路径诊断：`[SIG]` 128 MB 特征码扫描、`[MAPDUMP]` 每 3 秒 564 次 `ReadEx`、`[WIDGETSCAN]`、`[HUDCHAIN]` / `[HUDRW]`、`[MAPVIEW]`、`[MAP-PROJ2]`。
- `GetData` 的 CurrentBuild 路径与旧路径共享 `s_fnameCache`，世界切换（`Uworld` 变化）时清理。
- `g_healthCache` / `g_aliveCache` / `g_deathCache` 带互斥保护，世界变化时清空，超 8192 条自动清理。
- 新手/旧版地图、HUD、CharacterMovement 偏移集中到 `Offset` 表命名成员（`HudManager`、`MapWorldCenter`、`CharacterMovementLocation` 等），不再散落硬编码。
- `ScatterData` / `ScatterBoxData` 仅在 `开关.靶场 && 开关.大战场` 时跳过物资/盒子扫描（等价于非靶场且非大战场才执行）。

## 4. 构建与依赖

- 工具集 `v143`、C++17、x64；`Release|x64` 的 `IncludePath` / `LibraryPath` 使用 `$(DXSDK_DIR)`（默认 DirectX SDK June 2010 路径）、`$(SolutionDir)..\deps\vcpkg\installed\x64-windows`、`Imgui\libs\freetype` 与 `Physx 4.1\include` / `Physx 4.1\lib\release`。
- 第三方库：`vmm.lib` / `leechcore.lib`（DMA 延迟加载）、`freetype.lib`、`qrencode.lib`、`libz.lib`、PhysX 4.1 五个 lib。
- 编译选项：`Release|x64` 使用 `Level3` 警告、`SDLCheck`、默认 `/GS`（已移除 `TurnOffAllWarnings` 与 `/GS-` 冲突配置）；`Debug|x64` 同步了依赖目录、库与 `ConformanceMode=Default`。由于仓库只提供 Release/MD 版 PhysX 4.1 预编译库，`Debug|x64` 使用 `NDEBUG`、`MultiThreadedDLL` 和 `_ITERATOR_DEBUG_LEVEL=0` 与之对齐，可正常编译链接，但不启用 Debug CRT / STL 调试迭代器。`DXSDK_DIR` 默认指向 DirectX SDK June 2010，可在环境中覆盖。
- 构建命令：

```powershell
& "C:\BuildTools\MSBuild\Current\Bin\MSBuild.exe" `
  "AFG-Cheat-SJZ.sln" -p:Configuration=Release -p:Platform=x64 -m
```

若 `x64\Release\AFG-Cheat-SJZ.exe` 正在运行会锁定输出，可加 `-p:OutDir=<dir>\ -p:IntDir=<objdir>\` 输出到临时目录验证编译。`Debug|x64` 同理（`-p:Configuration=Debug`）。

已在本机验证：`Release|x64` 与 `Debug|x64` 均构建成功（输出到临时 `OutDir`，未覆盖/终止正在运行的目标 exe）。

## 5. 测试

- `tests/LoggerTests.cpp` / `LoggerTestPeer.cpp`：日志级别、跨编译单元共享设置、解析、过滤/路由、长消息和单行格式、OFF、8 线程 800 条并发输出测试，运行 `pwsh -NoProfile -File .\tests\RunLoggerTests.ps1`。
- `tests/IntelLocalClientTests.cpp`：vt_hook 协议 mock 测试（握手、绑定/PID 复用、单读、>64 KiB 拆分、批量打包、部分失败、回退、短读清零、1024 项上限、模块基址、未绑定拒绝），已用 MSVC `/W4 /WX` 编译运行通过。
- `tests/Atkf1BackendTests.cpp`：ATKF1 LeechCore 设备串校验、默认值、VMM 启动参数与失败保留旧值测试，运行 `powershell -NoProfile -File .\\tests\\RunAtkf1BackendTests.ps1`。
- `tests/LocalScatterTests.cpp`、`NamePoolTests.cpp`、`ExactReaderTests.cpp`、`CoordinateReaderTests.cpp`、`IntelLocalBackendTests.c`（7 个场景）：均已用 MSVC 编译运行通过。
- 其它测试脚本：`RunLocalScatterTests.ps1`、`RunNamePoolTests.ps1`、`RunExactReaderTests.ps1`、`RunCoordinateTests.ps1`、`RunIntelLocalBackendTests.ps1`（脚本默认 `clang++`）。本机无 `clang++` 时，可用 `vcvars64.bat` + `cl /std:c++17 /EHsc /W4 /WX` 手动编译上述 C++ 测试；C 测试使用 `/std:c11 /W4 /WX /Itests\intel_local_stubs /IMemory`。

## 6. 日志

通用日志入口为 `Function/Logger.h`，默认 `INFO`，可在“设置 → 日志输出 → 日志输出级别”中即时切换，并随“保存全部配置”写入 `Config.ini` 的 `LogLevel` 项。
启动时显式 `--log-level trace|debug|info|warn|error|fatal|off` 优先，否则沿用保存值；“重新加载配置”可恢复保存的级别。
周期统计使用 DEBUG，逐对象/逐点详情使用 TRACE，正常生命周期使用 INFO，异常按 WARN / ERROR / FATAL 分类。
统一输出时间、级别和模块，多线程记录整行输出；CLI 帮助和交互提示不受日志级别影响。
迁移范围、仍未接入的直接输出及用法见 [LOGGING.md](LOGGING.md)。
