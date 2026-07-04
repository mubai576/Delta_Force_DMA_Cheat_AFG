# AFG Project Analysis / AFG 项目说明

Languages: [English](#english) | [中文](#中文)

## English

### Overview

`AFG` is a Windows x64 C++ project organized as a Visual Studio solution. It is a DMA software project for the game `Delta Force` / `Delta Force: Hawk Ops` (`DeltaForceClient-Win64-Shipping.exe`). The project combines a console entry point, DMA/MemProcFS-based memory access wrappers, UE4-style math and game data structures, DirectX 11 + ImGui rendering, radar assets, configuration files, and input-device integrations.

The project root contains a single Visual Studio solution, one main C++ project, source modules grouped by responsibility, and a large set of image/data resources used by the UI and radar-related parts of the application. Its startup path is built around initializing the DMA layer, locating the Delta Force game process, resolving the module base, refreshing runtime data, and presenting that data through an ImGui/DirectX 11 interface.

### Project Root

```text
D:\AFG
```

Top-level files:

| File | Description |
|---|---|
| `AFG-Cheat-SJZ.sln` | Visual Studio solution file. |
| `AFG-Cheat-SJZ.vcxproj` | Main C++ project file with compiler, linker, include, and library settings. |
| `AFG-Cheat-SJZ.vcxproj.filters` | Visual Studio file grouping metadata. |
| `AFG-Cheat-SJZ.vcxproj.user` | User-local Visual Studio settings. |
| `main.cpp` | Application entry point. Handles early startup choices, DMA initialization, target process lookup, thread startup, and UI initialization. |
| `main.h` | Entry-related header file. |
| `struct.h` | Shared project structures, enums, and data types used across reading, rendering, configuration, and UI modules. |
| `Config.ini` | Main runtime configuration for drawing, display, colors, feature toggles, distances, text sizes, and item display. |
| `WeaponConfig.ini` | Weapon-related configuration values. |
| `weapon_configs.txt` | Additional weapon configuration data. |
| `Draw.json` | Drawing-related JSON configuration. |
| `imgui.ini` | ImGui window/layout state file. |
| `apex.ttf` | Font resource used by the interface in the extracted working tree; ignored in the GitHub source layout as a local resource payload. |
| `Radar.png` | Radar-related image resource. |

### Directory Layout

| Directory | Role |
|---|---|
| `AimBot/` | Target handling, prediction helpers, mouse/input movement helpers, trigger state, lock state, and movement delta calculation. |
| `Draw/` | Foreground drawing entry point, skeleton line definitions, vector rotation helper, and drawing-time state helpers. |
| `Function/` | General helper layer: config load/save, texture loading, item database initialization, hotkey monitoring, coordinate conversion, radar conversion, text rendering, color conversion, device scanning, map/item helpers, and weapon config checks. |
| `Imgui/` | Bundled ImGui source, DirectX 11/Win32 backend files, FreeType integration headers, UI resources, and generated image headers. Large generated font/texture payloads are treated as local resources. |
| `ImguiBase/` | Higher-level ImGui and DirectX initialization wrapper used by the main entry flow. |
| `Json/` | JSON-related source/support files used by configuration or resource data. |
| `KmBox/` | KmBox BPro and KmBox Net input-device wrappers. |
| `Memory/` | DMA/MemProcFS layer, VMMDLL wrappers, process/module lookup, CR3 handling, scatter read helpers, registry helpers, keyboard state reading, and remote key detection. |
| `Menu/` | Menu UI logic and configuration-facing controls. |
| `Physx 4.1/` | PhysX 4.1 headers referenced by the project. Binary library payloads are treated as local build dependencies. |
| `Radar/` | Radar-related source/resource set. The large Boost dependency tree is treated as a local dependency payload. |
| `Read/` | Runtime data collection declarations: actor traversal, game data refresh, camera reads, scatter read threads, map/radar data, and CR3 thread entry points. |
| `RTModel/` | Runtime model/resource initialization layer. |
| `UE4Math/` | UE4-style math primitives: vector, matrix, quaternion, rotator, and transform implementations. |
| `Update/` | Main data model definitions and update logic for game state, actors, characters, map objects, items, attributes, offsets, and draw-facing snapshots. |
| `x64/` | Local build output and intermediate files. |

### Solution And Build Configuration

The Visual Studio project is configured as a Windows console application. The `Release|x64` configuration is the most complete configuration in the project file.

| Item | Value |
|---|---|
| Visual Studio toolset | `v143` |
| Windows SDK | `10.0` |
| Main architecture | `x64` |
| Language standard | `stdcpp17` for `Release|x64` |
| Character set | Unicode |
| Subsystem | Console |
| Runtime library | `MultiThreadedDLL` in `Release|x64` |
| Multiprocessor compilation | Enabled in `Release|x64` |
| Warning level | Disabled in `Release|x64` |
| Disabled warning | `4996` |

Main linker dependencies in `Release|x64`:

| Category | Libraries |
|---|---|
| DirectX / rendering | `d3d11.lib`, `d3dcompiler.lib`, `dxgi.lib` |
| Fonts | `freetype.lib` |
| Windows support | `DbgHelp.lib`, `wldap32.lib`, `Crypt32.lib`, `SetupAPI.lib`, `ws2_32.lib` |
| DMA / MemProcFS | `leechcore.lib`, `vmm.lib` |
| PhysX | `PhysX_64.lib`, `PhysXCommon_64.lib`, `PhysXFoundation_64.lib`, `PhysXCooking_64.lib`, `PhysXExtensions_static_64.lib` |

Include and library paths referenced by `Release|x64`:

```text
C:\Program Files (x86)\Microsoft DirectX SDK (June 2010)\Include
C:\Program Files (x86)\Microsoft DirectX SDK (June 2010)\Lib\x64
C:\Program Files (x86)\Microsoft Visual Studio\freetype\include
C:\Program Files (x86)\Microsoft Visual Studio\freetype\win64
$(SolutionDir)Imgui\backends
$(SolutionDir)Physx 4.1\include
$(SolutionDir)Imgui\libs\freetype\include
Physx 4.1\lib\relsase
Imgui\libs\freetype\win64
Memory\libs
```

### Startup Flow

The application starts in `main.cpp`. The source shows a compact startup path that connects the memory layer, target process discovery, runtime state initialization, worker threads, and the ImGui frontend.

High-level sequence:

1. Ask whether dynamic CR3 handling should be enabled.
2. If enabled, ask which CR3 handling mode should be used.
3. Initialize the DMA access handle through `mem::DMA_Initialize()`.
4. Retry DMA initialization until a handle is available.
5. Locate `DeltaForceClient-Win64-Shipping.exe`.
6. Resolve the process ID and module base address.
7. If the process or module base is unavailable, refresh VMMDLL state and retry.
8. Initialize keyboard state access through `key.InitKeyboard()`.
9. Initialize camera/screen information through `GameCamera.Initialize()`.
10. Resolve the current working directory and enumerate font files.
11. Initialize runtime model resources through `RTModel::Init()`.
12. Start data, scatter, camera, box, update, target, radar, and CR3 worker threads.
13. Initialize the ImGui/DirectX 11 interface with `ImGUI_Init()`.

Source-level chain:

```text
main.cpp
  -> console startup options
  -> mem::DMA_Initialize()
  -> mem::Get_Process_Id()
  -> mem::Get_Moduleaddr()
  -> key.InitKeyboard()
  -> GameCamera.Initialize()
  -> RTModel::Init()
  -> GetData / ScatterData / ScatterCamera / ScatterBoxData
  -> UpMode / AimThread / radar thread / CR3 thread
  -> ImGUI_Init()
```

### Core Modules

#### Memory

`Memory/` provides the low-level access layer. The headers expose VMMDLL/MemProcFS-related handles, process lookup helpers, module base lookup, CR3 handling, scatter read helpers, registry helpers, keyboard state support, and typed read wrappers.

Key elements visible from `Memory/Mem.h`:

| Symbol | Role |
|---|---|
| `DmaData::vHandle` | Global VMMDLL/MemProcFS handle. |
| `DmaData::PID` | Active target process ID. |
| `mem::Baseaddr` | Target module base address. |
| `mem::DMA_Initialize()` | Initializes the DMA/MemProcFS access layer. |
| `mem::Get_Process_Id()` | Resolves a process ID by process name. |
| `mem::Get_Moduleaddr()` | Resolves a module base address in a target process. |
| `mem::FixCr3()` / `mem::FixCr32()` | CR3-related recovery/handling helpers. |
| `mem::scatterInit()` / `scatterPrep()` / `scatterRead()` | Scatter read setup and execution helpers. |
| `mem::Read<T>()` / `mem::ReadEx<T>()` | Typed memory read wrappers. |
| `c_keys` | Keyboard and mouse state reader. |

#### Read And Update

`Read/` and `Update/` define the runtime data collection and data-model layers. `Read/Read.h` declares thread entry points for game data collection, scatter reads, camera data, radar updates, and CR3 handling. `Update/Update.h` contains larger runtime structures such as game state, actor wrappers, character data, bone arrays, player attributes, map objects, item classification, visibility-related fields, and draw-facing state.

The data layer is organized around recurring background refresh:

```text
GetData()
ScatterData()
ScatterCamera()
ScatterBoxData()
UpMode()
radar thread
CR3 thread
```

#### Rendering And Interface

The UI/rendering side is built around ImGui and DirectX 11. `Imgui/` contains the bundled ImGui implementation and backend files, while `ImguiBase/` wraps initialization. `Draw/` contains drawing entry points and skeleton connection tables. `Menu/` contains menu presentation logic. `Function/` provides the drawing helpers used across these layers.

Visible rendering/configuration areas include:

| Area | Examples |
|---|---|
| Player drawing | Boxes, lines, skeletons, head markers, view lines, names, distance, team, hero, armor/helmet, held item, health. |
| Boss/AI drawing | Separate display toggles, distances, colors, and text sizes. |
| Item drawing | Item name, image, distance, value-related display, and item details. |
| Radar | World/map coordinate conversion and radar positioning helpers. |
| Style | Colors, line thickness, text sizes, merge settings, and custom style toggles. |

#### AimBot And Input

`AimBot/` contains target and movement calculation declarations. The header includes helpers for flight time, drop calculation, distance calculation, prediction, target locking state, trigger state, and movement output. It also references `KmBox/`, which provides wrappers for external input devices.

Main visible concepts:

| Area | Details |
|---|---|
| Target state | Current target, previous target, trigger target, lock flags. |
| Prediction | Distance, flight time, drop, velocity offset, and iterative correction. |
| Movement | Mouse movement helpers and movement delta calculation. |
| Input backends | KmBox Net and BPro wrapper usage. |

#### UE4Math

`UE4Math/` provides math primitives used by the data and rendering layers. The directory contains vector, matrix, quaternion, rotator, and transform source/header pairs. These types support world-to-screen conversion, bone transforms, orientation math, and radar/map coordinate transforms.

### Configuration And Assets

`Config.ini` contains the main display and behavior configuration. It includes flags and values for player drawing, boss drawing, AI drawing, item display, colors, distances, text sizes, warning display, and layout behavior.

Representative configuration groups:

| Group | Examples |
|---|---|
| Player display | Box, line, skeleton, head, view line, distance, name, team, hero, armor, held item, health. |
| Alert display | Warning line, warning distance, warning size, warning color. |
| Visual style | Box type, health type, health bar position, thickness, text size, custom style. |
| Boss display | Boss box, line, skeleton, head, distance, name, health, armor, colors, distance, text size. |
| AI display | AI box, line, skeleton, head, distance, name, health, armor, colors, distance, text size, filtering. |
| Item display | Item name, item image, item distance, item detail display. |

Resource-heavy areas:

| Path | Contents |
|---|---|
| `Imgui/image/` | Large set of generated image header resources. |
| `Radar/` | Radar-related resources and data files. |
| `Imgui/IMGUI/` | ImGui core, DirectX/Win32 backend, FreeType support, texture helpers, and UI utility headers; very large generated headers are local resources. |
| `Physx 4.1/` | PhysX include tree; binary libraries are expected as local build dependencies. |
| `Memory/libs/` | Libraries used by the memory access layer. |

### File Count Notes

The extracted tree contains more than seventeen thousand files before publish cleanup. Most of that count comes from radar dependencies and image resource directories rather than from the C++ source modules. In the GitHub publish layout, local build outputs, large generated resource payloads, and the largest vendored dependency payloads are ignored so the repository remains practical to clone.

Approximate directory emphasis:

| Directory | Relative size |
|---|---|
| `Radar/` | Radar source/resources; large Boost payload is handled as a local dependency. |
| `Imgui/` | UI/image/font/backend directory; large generated assets are handled as local resources. |
| `Physx 4.1/` | Third-party include tree; binary libraries are handled as local dependencies. |
| Source modules such as `AimBot/`, `Draw/`, `Function/`, `Read/`, `RTModel/`, `Menu/` | Small, focused C++ modules. |

### Suggested Reading Order

For a quick structural pass:

```text
main.cpp
AFG-Cheat-SJZ.vcxproj
Memory/Mem.h
Read/Read.h
Update/Update.h
Function/Function.h
Draw/Draw.h
Menu/Menu.h
AimBot/AimBot.h
ImguiBase/imguibase.h
```

For a deeper source pass:

```text
main.cpp
Memory/Mem.cpp
Memory/MemIO.cpp
Read/Read.cpp
Update/Update.cpp
Function/Function.cpp
Draw/Draw.cpp
Menu/Menu.cpp
AimBot/AimBot.cpp
Radar/Radar.cpp
RTModel/RTModel.cpp
UE4Math/*.cpp
```

### Summary

`AFG` is a centralized Windows C++ DMA software project for Delta Force. It connects DMA/MemProcFS memory access, game-state data structures, DirectX 11 + ImGui rendering, runtime configuration, radar resources, input-device wrappers, and target-processing logic. The project is easiest to understand from `main.cpp`, then by following the flow into `Memory/`, `Read/`, `Update/`, `Function/`, and the rendering/UI modules.

## 中文

### 概览

`AFG` 是一个使用 Visual Studio 组织的 Windows x64 C++ 工程，也是一款面向《三角洲行动》客户端 `DeltaForceClient-Win64-Shipping.exe` 的 DMA 软件项目。项目把控制台入口、DMA/MemProcFS 内存访问封装、UE4 风格数学与数据结构、DirectX 11 + ImGui 渲染、雷达资源、配置文件和输入设备集成放在同一个工程树中。

工程根目录包含一个 Visual Studio solution、一个主要 C++ project、按职责划分的源码模块，以及用于界面和雷达相关功能的大量图片与数据资源。它的启动链路围绕 DMA 层初始化、查找《三角洲行动》游戏进程、解析模块基址、刷新运行时数据，并通过 ImGui/DirectX 11 界面呈现数据。

### 项目根目录

```text
D:\AFG
```

顶层文件：

| 文件 | 说明 |
|---|---|
| `AFG-Cheat-SJZ.sln` | Visual Studio solution 文件。 |
| `AFG-Cheat-SJZ.vcxproj` | 主 C++ 工程文件，包含编译、链接、include 和 library 配置。 |
| `AFG-Cheat-SJZ.vcxproj.filters` | Visual Studio 文件分组元数据。 |
| `AFG-Cheat-SJZ.vcxproj.user` | 本地用户级 Visual Studio 设置。 |
| `main.cpp` | 程序入口，负责启动选项、DMA 初始化、目标进程查询、线程启动和 UI 初始化。 |
| `main.h` | 入口相关头文件。 |
| `struct.h` | 工程共享结构体、枚举和类型定义，供读取、渲染、配置和 UI 模块使用。 |
| `Config.ini` | 主运行配置，覆盖绘制、显示、颜色、功能开关、距离、文本大小和物品显示。 |
| `WeaponConfig.ini` | 武器相关配置。 |
| `weapon_configs.txt` | 额外武器配置数据。 |
| `Draw.json` | 绘制相关 JSON 配置。 |
| `imgui.ini` | ImGui 窗口和布局状态文件。 |
| `apex.ttf` | 解压工作树中的界面字体资源；GitHub 源码发布版中作为本地资源载荷忽略。 |
| `Radar.png` | 雷达相关图片资源。 |

### 目录结构

| 目录 | 职责 |
|---|---|
| `AimBot/` | 目标处理、预测辅助、鼠标/输入移动辅助、触发状态、锁定状态和移动量计算。 |
| `Draw/` | 前景绘制入口、骨骼连线定义、向量旋转辅助和绘制阶段状态辅助。 |
| `Function/` | 通用辅助层：配置读写、纹理加载、物品数据库初始化、热键监控、坐标转换、雷达转换、文本绘制、颜色转换、设备扫描、地图/物品辅助和武器配置检查。 |
| `Imgui/` | 内置 ImGui 源码、DirectX 11/Win32 后端、FreeType 集成头文件、界面资源和生成的图片头文件；大型生成字体/纹理载荷作为本地资源处理。 |
| `ImguiBase/` | ImGui 和 DirectX 初始化的上层封装，由主入口流程调用。 |
| `Json/` | JSON 相关源码或支持文件，用于配置或资源数据。 |
| `KmBox/` | KmBox BPro 和 KmBox Net 输入设备封装。 |
| `Memory/` | DMA/MemProcFS 层、VMMDLL 封装、进程/模块查询、CR3 处理、scatter read 辅助、注册表辅助、键盘状态读取和远程按键检测。 |
| `Menu/` | 菜单 UI 逻辑和面向配置项的控件。 |
| `Physx 4.1/` | 工程引用的 PhysX 4.1 头文件；二进制库文件作为本地构建依赖处理。 |
| `Radar/` | 雷达相关源码和资源集合；体积较大的 Boost 依赖树作为本地依赖处理。 |
| `Read/` | 运行时数据采集声明：actor 遍历、游戏数据刷新、相机读取、scatter 读取线程、地图/雷达数据和 CR3 线程入口。 |
| `RTModel/` | 运行时模型或资源初始化层。 |
| `UE4Math/` | UE4 风格数学基础类型：向量、矩阵、四元数、旋转和变换。 |
| `Update/` | 游戏状态、actor、角色、地图对象、物品、属性、偏移和绘制快照相关的数据结构与更新逻辑。 |
| `x64/` | 本地构建输出和中间文件。 |

### 解决方案与构建配置

Visual Studio 工程配置为 Windows 控制台应用。`Release|x64` 是工程文件中配置最完整的构建项。

| 项目 | 内容 |
|---|---|
| Visual Studio 工具集 | `v143` |
| Windows SDK | `10.0` |
| 主要架构 | `x64` |
| 语言标准 | `Release|x64` 使用 `stdcpp17` |
| 字符集 | Unicode |
| 子系统 | Console |
| 运行库 | `Release|x64` 使用 `MultiThreadedDLL` |
| 多处理器编译 | `Release|x64` 启用 |
| 警告级别 | `Release|x64` 关闭 |
| 禁用警告 | `4996` |

`Release|x64` 的主要链接依赖：

| 分类 | 库 |
|---|---|
| DirectX / 渲染 | `d3d11.lib`, `d3dcompiler.lib`, `dxgi.lib` |
| 字体 | `freetype.lib` |
| Windows 支持 | `DbgHelp.lib`, `wldap32.lib`, `Crypt32.lib`, `SetupAPI.lib`, `ws2_32.lib` |
| DMA / MemProcFS | `leechcore.lib`, `vmm.lib` |
| PhysX | `PhysX_64.lib`, `PhysXCommon_64.lib`, `PhysXFoundation_64.lib`, `PhysXCooking_64.lib`, `PhysXExtensions_static_64.lib` |

`Release|x64` 引用的 include 和 library 路径：

```text
C:\Program Files (x86)\Microsoft DirectX SDK (June 2010)\Include
C:\Program Files (x86)\Microsoft DirectX SDK (June 2010)\Lib\x64
C:\Program Files (x86)\Microsoft Visual Studio\freetype\include
C:\Program Files (x86)\Microsoft Visual Studio\freetype\win64
$(SolutionDir)Imgui\backends
$(SolutionDir)Physx 4.1\include
$(SolutionDir)Imgui\libs\freetype\include
Physx 4.1\lib\relsase
Imgui\libs\freetype\win64
Memory\libs
```

### 启动流程

程序从 `main.cpp` 启动。源码展示的启动路径比较集中，依次连接内存访问层、目标进程发现、运行时状态初始化、后台线程和 ImGui 前端。

高层顺序：

1. 询问是否启用动态 CR3 处理。
2. 如果启用，继续询问 CR3 处理模式。
3. 通过 `mem::DMA_Initialize()` 初始化 DMA 访问句柄。
4. 如果句柄不可用，循环重试 DMA 初始化。
5. 查找 `DeltaForceClient-Win64-Shipping.exe`。
6. 获取目标进程 PID 和模块基址。
7. 如果进程或模块基址不可用，刷新 VMMDLL 状态并继续重试。
8. 通过 `key.InitKeyboard()` 初始化键盘状态读取。
9. 通过 `GameCamera.Initialize()` 初始化相机和屏幕信息。
10. 解析当前工作目录并枚举字体文件。
11. 通过 `RTModel::Init()` 初始化运行时模型资源。
12. 启动数据、scatter、相机、盒子、更新、目标处理、雷达和 CR3 相关后台线程。
13. 通过 `ImGUI_Init()` 初始化 ImGui/DirectX 11 界面。

源码层链路：

```text
main.cpp
  -> 控制台启动选项
  -> mem::DMA_Initialize()
  -> mem::Get_Process_Id()
  -> mem::Get_Moduleaddr()
  -> key.InitKeyboard()
  -> GameCamera.Initialize()
  -> RTModel::Init()
  -> GetData / ScatterData / ScatterCamera / ScatterBoxData
  -> UpMode / AimThread / 雷达线程 / CR3线程
  -> ImGUI_Init()
```

### 核心模块

#### Memory

`Memory/` 提供底层访问层。头文件暴露 VMMDLL/MemProcFS 相关句柄、进程查询、模块基址查询、CR3 处理、scatter read、注册表辅助、键盘状态支持和模板化读取封装。

从 `Memory/Mem.h` 可见的关键元素：

| 符号 | 职责 |
|---|---|
| `DmaData::vHandle` | 全局 VMMDLL/MemProcFS 句柄。 |
| `DmaData::PID` | 当前目标进程 PID。 |
| `mem::Baseaddr` | 目标模块基址。 |
| `mem::DMA_Initialize()` | 初始化 DMA/MemProcFS 访问层。 |
| `mem::Get_Process_Id()` | 按进程名解析进程 PID。 |
| `mem::Get_Moduleaddr()` | 在目标进程中解析模块基址。 |
| `mem::FixCr3()` / `mem::FixCr32()` | CR3 相关恢复或处理辅助。 |
| `mem::scatterInit()` / `scatterPrep()` / `scatterRead()` | scatter read 初始化、准备和读取辅助。 |
| `mem::Read<T>()` / `mem::ReadEx<T>()` | 模板化内存读取封装。 |
| `c_keys` | 键盘和鼠标状态读取器。 |

#### Read And Update

`Read/` 和 `Update/` 构成运行时数据采集与数据模型层。`Read/Read.h` 声明游戏数据采集、scatter 读取、相机数据、雷达更新和 CR3 处理等线程入口。`Update/Update.h` 包含更大的运行时结构，例如游戏状态、actor 封装、角色数据、骨骼数组、玩家属性、地图对象、物品分类、可见性相关字段和绘制侧快照。

数据层围绕周期性后台刷新组织：

```text
GetData()
ScatterData()
ScatterCamera()
ScatterBoxData()
UpMode()
雷达线程
CR3线程
```

#### Rendering And Interface

界面与渲染侧基于 ImGui 和 DirectX 11。`Imgui/` 包含内置 ImGui 实现和后端文件，`ImguiBase/` 封装初始化流程。`Draw/` 包含绘制入口和骨骼连接表。`Menu/` 包含菜单展示逻辑。`Function/` 提供这些层共同使用的绘制辅助。

可见的渲染和配置范围包括：

| 范围 | 示例 |
|---|---|
| 玩家绘制 | 方框、射线、骨骼、头部、视线、名称、距离、团队、英雄、头甲、手持、健康。 |
| Boss / AI 绘制 | 独立显示开关、距离、颜色和文本大小。 |
| 物品绘制 | 物品名称、图片、距离、价值相关显示和物品详情。 |
| 雷达 | 世界/地图坐标转换和雷达位置计算辅助。 |
| 样式 | 颜色、线条粗细、文本大小、合并设置和自定义样式开关。 |

#### AimBot And Input

`AimBot/` 包含目标与移动计算声明。头文件中有飞行时间、下坠、距离、预测、目标锁定状态、触发状态和移动输出相关辅助。该模块也引用 `KmBox/`，后者提供外部输入设备封装。

主要可见概念：

| 范围 | 细节 |
|---|---|
| 目标状态 | 当前目标、上次目标、触发目标、锁定标志。 |
| 预测 | 距离、飞行时间、下坠、速度偏移和迭代修正。 |
| 移动 | 鼠标移动辅助和移动量计算。 |
| 输入后端 | KmBox Net 和 BPro 封装。 |

#### UE4Math

`UE4Math/` 提供数据读取与渲染层使用的数学基础类型。目录中包含向量、矩阵、四元数、旋转和变换的源码/头文件。这些类型用于世界坐标到屏幕坐标转换、骨骼变换、方向计算和雷达/地图坐标转换。

### 配置与资源

`Config.ini` 是主显示与行为配置文件，包含玩家绘制、Boss 绘制、AI 绘制、物品显示、颜色、距离、文本大小、预警显示和布局行为等配置。

代表性配置组：

| 分组 | 示例 |
|---|---|
| 玩家显示 | 方框、射线、骨骼、头部、视线、距离、名称、团队、英雄、头甲、手持、健康。 |
| 预警显示 | 被瞄射线、预警距离、预警大小、预警颜色。 |
| 视觉样式 | 方框类型、健康类型、血条位置、粗细、文本大小、自定义样式。 |
| Boss 显示 | Boss 方框、射线、骨骼、头部、距离、名称、健康、头甲、颜色、距离、文本大小。 |
| AI 显示 | AI 方框、射线、骨骼、头部、距离、名称、健康、头甲、颜色、距离、文本大小、智能过滤。 |
| 物品显示 | 物品名称、物品图片、物品距离和物品详情显示。 |

资源较集中的目录：

| 路径 | 内容 |
|---|---|
| `Imgui/image/` | 大量生成的图片头文件资源。 |
| `Radar/` | 雷达相关资源和数据文件。 |
| `Imgui/IMGUI/` | ImGui 核心、DirectX/Win32 后端、FreeType 支持、纹理辅助和 UI 工具头文件；超大的生成头文件作为本地资源处理。 |
| `Physx 4.1/` | PhysX include 目录树；二进制库作为本地构建依赖。 |
| `Memory/libs/` | 内存访问层使用的库文件。 |

### 文件数量说明

解压后的完整工程树包含一万七千多个文件。文件数量主要集中在雷达依赖和图片资源目录，而不是 C++ 源码模块本身。GitHub 发布版会忽略本地构建输出、大型生成资源载荷和体积最大的 vendored 依赖载荷，方便仓库克隆和浏览。

大致目录占比：

| 目录 | 相对规模 |
|---|---|
| `Radar/` | 雷达源码和资源；大型 Boost 载荷按本地依赖处理。 |
| `Imgui/` | UI、图片、字体和后端目录；大型生成资产按本地资源处理。 |
| `Physx 4.1/` | 第三方 include 目录树；二进制库按本地依赖处理。 |
| `AimBot/`、`Draw/`、`Function/`、`Read/`、`RTModel/`、`Menu/` 等源码模块 | 较小且职责集中。 |

### 建议阅读顺序

快速了解结构：

```text
main.cpp
AFG-Cheat-SJZ.vcxproj
Memory/Mem.h
Read/Read.h
Update/Update.h
Function/Function.h
Draw/Draw.h
Menu/Menu.h
AimBot/AimBot.h
ImguiBase/imguibase.h
```

深入阅读源码：

```text
main.cpp
Memory/Mem.cpp
Memory/MemIO.cpp
Read/Read.cpp
Update/Update.cpp
Function/Function.cpp
Draw/Draw.cpp
Menu/Menu.cpp
AimBot/AimBot.cpp
Radar/Radar.cpp
RTModel/RTModel.cpp
UE4Math/*.cpp
```

### 总结

`AFG` 是一个面向《三角洲行动》的集中式 Windows C++ DMA 软件项目，主要连接 DMA/MemProcFS 内存访问、游戏状态数据结构、DirectX 11 + ImGui 渲染、运行配置、雷达资源、输入设备封装和目标处理逻辑。理解项目时可以从 `main.cpp` 开始，再沿着流程阅读 `Memory/`、`Read/`、`Update/`、`Function/` 和渲染/UI 相关模块。
