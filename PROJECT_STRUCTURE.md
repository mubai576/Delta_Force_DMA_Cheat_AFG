# Delta_Force_DMA_Cheat_AFG 项目结构说明

## 1. 项目概览

`Delta_Force_DMA_Cheat_AFG` 是一个基于 **Visual Studio（`v143` / C++17 / x64）** 构建的 Windows 控制台 + DirectX 11 Overlay 工程（解决方案：[AFG-Cheat-SJZ.sln](AFG-Cheat-SJZ.sln)，工程文件：[AFG-Cheat-SJZ.vcxproj](AFG-Cheat-SJZ.vcxproj)）。项目面向 Unreal Engine 4 客户端进程 `DeltaForceClient-Win64-Shipping.exe`，通过 DMA（LeechCore / MemProcFS）读取目标进程内存，并结合 PhysX 4.1 场景射线检测、ImGui 渲染、KmBox 硬件外设通信与外部雷达数据推送实现各核心子系统。

---

## 2. 目录与文件总览

```text
Delta_Force_DMA_Cheat_AFG/
├── main.cpp / main.h              # 程序入口、DMA/CR3 初始化、后台线程启动、ImGui 主循环
├── struct.h                       # 全局数据结构、实体基类结构、配置结构与偏移定义
├── AFG-Cheat-SJZ.sln / .vcxproj   # Visual Studio 工程文件（v143, C++17, Release|x64）
├── Config.ini / WeaponConfig.ini  # 运行时配置与分武器参数配置
├── Draw.json / weapon_configs.txt # 绘制与武器配置数据
├── Radar.png                      # 外部雷达连接二维码输出文件
├── Memory/                        # DMA 内存读取层（LeechCore / VMMDLL 封装、Scatter Read、CR3 修复、远程按键状态）
│   ├── Mem.h / Mem.cpp
│   ├── MemIO.h / MemIO.cpp
│   └── libs/                      # leechcore.lib / vmm.lib 及对应头文件
├── Read/                          # 多线程内存采集与调度循环（实体扫描、Scatter 批量读取、相机/盒子/雷达/CR3 线程）
│   └── Read.h / Read.cpp
├── Update/                        # UE4 游戏对象模型与状态更新（GameData、GActor、Character、Pickup、Box、CodedLock、Exit）
│   └── Update.h / Update.cpp
├── UE4Math/                       # UE4 数学库（FVector、FRotator、FQuat、FMatrix、FTransform）
├── RTModel/                       # 基于 PhysX 4.1 的离线/场景碰撞模型加载与可视性射线检测
│   └── RTModel.h / RTModel.cpp
├── Draw/                          # 基于 ImGui DrawList 的 2D/3D 画面绘制（骨骼、方框、血条、物资、容器、地图点位）
│   └── Draw.h / Draw.cpp
├── Menu/                          # ImGui 交互式菜单界面与参数配置面板
│   └── Menu.h / Menu.cpp
├── ImguiBase/                     # DirectX 11 + Win32 窗口、字体与纹理资源初始化
│   └── imguibase.h / imguibase.cpp
├── AimBot/                        # 弹道预判（速度/重力下坠迭代）、目标筛选与鼠标移动控制线程
│   └── AimBot.h / AimBot.cpp
├── KmBox/                         # 外部键鼠硬件协议封装
│   ├── Bpro/                      # 串口通信（COM.h / KmBox.h / KmBox.cpp）
│   └── Net/                       # 网络通信（kmboxNet.h / kmboxNet.cpp / HidTable.h）
├── Radar/                         # 外部雷达数据序列化、Socket 推送与二维码生成（qrencode）
│   ├── Radar.h / Radar.cpp
│   ├── Json/                      # cJSON / CJsonObject
│   └── nlohmann/                  # nlohmann/json
├── Function/                      # 通用工具函数（WorldToScreen、FName 缓存、物品/武器/护甲字典、配置读写、图片纹理映射）
│   └── Function.h / Function.cpp
└── 第三方依赖目录/
    ├── Imgui/                     # Dear ImGui + DX11/Win32 后端 + FreeType + stb_image + 自定义控件
    ├── Physx 4.1/                 # NVIDIA PhysX 4.1 头文件与库文件
    └── Json/                      # JSON 辅助库
```

---

## 3. 核心模块职责与代码规模

| 模块 | 核心文件 | 代码行数 | 主要职责 |
| :--- | :--- | ---: | :--- |
| **入口与调度** | `main.cpp` | ~121 | 交互式选择动态 CR3 模式，初始化 DMA 与目标进程基址，初始化远程键盘监听与 PhysX 模型，拉起 8 个后台工作线程，随后在主线程进入 `ImGUI_Init()` 渲染循环。 |
| **全局定义** | `struct.h` | ~630 | 定义 `FMinimalViewInfo`、`World`、`TArray`、`Ver`（网格模型二进制读写）、`WeaponConfig`、`武器配置`、`Offset` 以及菜单开关配置结构。 |
| **DMA 内存层** | `Memory/Mem.h`, `Memory/Mem.cpp`, `Memory/MemIO.cpp` | ~757 | 封装 `vmm.lib` / `leechcore.lib`，提供进程与模块查找、特征码扫描、`FixCr3` / `FixCr32`、Scatter Read 批量读取，以及通过读取目标机 `win32k` 导出（`gafAsyncKeyStateExport`）实现远程热键状态检测（`c_keys`）。 |
| **游戏对象层** | `Update/Update.h`, `Update/Update.cpp` | ~579 | 维护 `GData` 全局缓存及 `GameData`、`GActor`、`Character`（含骨骼 ID、装备护甲、武器、血量）、`Pickup`、`Box`、`CodedLock`、`Exit` 等对象类的分类判定与 Scatter 读取逻辑。 |
| **数据采集线程** | `Read/Read.h`, `Read/Read.cpp` | ~912 | 实现各后台采集循环（`GetData`、`ScatterData`、`ScatterCamera`、`ScatterBoxData`、`UpMode`、`雷达线程`、`CR3线程`）以及大小地图坐标投影（`Map` 命名空间）。 |
| **可视检测** | `RTModel/RTModel.h`, `RTModel/RTModel.cpp` | ~972 | 使用 **PhysX 4.1** 构建离线/地图碰撞网格（支持靶场、零号大坝、长弓溪谷、巴克什、航天基地、潮汐监狱等地图），通过 `RTModel::IsVisible(Start, End)` 做射线遮挡检测。 |
| **渲染与 UI** | `ImguiBase/imguibase.cpp`, `Draw/Draw.cpp`, `Menu/Menu.cpp` | ~3894 | `ImguiBase` 负责 DX11 SwapChain、覆盖窗口、FreeType 字体与纹理加载；`Draw` 负责将 `GData` 实体投影到屏幕并绘制；`Menu` 负责交互配置界面。 |
| **控制与外设** | `AimBot/AimBot.h`, `AimBot/AimBot.cpp`, `KmBox/` | ~670+ | `AimThread` 执行目标筛选、弹道飞行时间与下坠迭代预判（`predictTarget`），并通过 `KmBox/Bpro`（串口）或 `KmBox/Net`（网络）发送相对位移指令。 |
| **外部雷达** | `Radar/Radar.h`, `Radar/Radar.cpp` | ~148 | 将玩家、物品与死亡箱数据打包发送至外部雷达服务端，并支持生成连接二维码（`Radar.png`）。 |
| **工具与静态表** | `Function/Function.h`, `Function/Function.cpp` | ~4690 | 包含 3D 到 2D/4D 投影（`WorldToScreen2D/4D`）、`FName` 解密与缓存、INI 配置文件持久化、大量物品 ID/武器/干员/头甲映射表以及静态纹理指针定义。 |
| **UE4 数学库** | `UE4Math/*` | — | 提供 `FVector`、`FRotator`、`FQuat`、`FMatrix`、`FTransform` 等基础几何与矩阵运算支持。 |

---

## 4. 运行时线程模型与数据流

程序在 `main.cpp` 中采用**多线程生产者-消费者架构**，通过 `Update.h` 中声明的互斥锁与读写锁（`DataA`、`DataAA`、`DataB`、`DrawA`、`DrawB`、`DrawC`）在线程间同步 `GData` 状态：

```mermaid
flowchart LR
    DMA["DMA 设备 (VMMDLL / LeechCore)"] --> CR3["CR3线程 (动态CR3维护)"]
    DMA --> GetData["GetData (遍历 UWorld/ULevel Actor)"]
    DMA --> ScatterCam["ScatterCamera (高频刷新相机与矩阵)"]
    GetData -->|DataA / DataAA / DataB| ScatterData["ScatterData (批量读取角色/骨骼/装备)"]
    GetData -->|DataB| ScatterBox["ScatterBoxData (批量读取容器物品)"]
    GetData --> UpMode["UpMode (按地图加载 PhysX 碰撞模型)"]

    ScatterData -->|DrawA / DrawB / DrawC| GData["GData 全局渲染与状态快照"]
    ScatterCam --> GData
    ScatterBox --> GData
    UpMode --> PhysX["RTModel (PhysX 4.1 射线检测)"]

    GData --> MainLoop["主线程 ImGUI_Init (DX11 Draw + Menu)"]
    GData --> AimThread["AimThread (弹道预判与瞄准)"]
    PhysX --> AimThread
    AimThread --> KmBox["KmBox (Bpro 串口 / Net 网络)"]
    GData --> RadarThread["雷达线程 (Socket 推送外部雷达)"]
```

各线程简要职责如下：

1. **`CR3线程`**：周期性维护或修复动态 CR3 页表映射。
2. **`GetData`**：遍历 UE4 `UWorld` → `ULevel` / `ULevels` 下的 Actor 数组，按 `ClassName` 分类为角色、地面物资、容器、密码锁、撤离点等。
3. **`ScatterData`**：利用 VMMDLL Scatter Read 批量拉取角色属性、骨骼变换、血量、装备与武器信息，并写入渲染快照（如 `DrawACharacter`）。
4. **`ScatterCamera`**：高频刷新相机视角（`ACamera`）与视图矩阵（`AMatrix`），保障画面投影与瞄准计算的低延迟。
5. **`ScatterBoxData`**：专门批量更新容器/死亡箱内的物品列表。
6. **`UpMode`**：根据当前地图状态动态加载或卸载 `RTModel` 中的 PhysX 碰撞模型。
7. **`AimThread`**：读取相机、骨骼与可见性状态，执行目标计算并驱动 KmBox 外设。
8. **`雷达线程`**：定时将当前局内实体状态推送到外部雷达服务。
9. **主线程（`ImGUI_Init`）**：运行 Win32 消息循环与 DX11 帧渲染，每帧调用 `Draw()` 与 `Menu()`。

---

## 5. 构建配置与关键依赖

`AFG-Cheat-SJZ.vcxproj` 的主要依赖与编译配置集中在 **`Release|x64`** 下：

- **工具集与标准**：MSVC `v143`、`stdcpp17`、Unicode 字符集、多处理器编译（`/MP`）。
- **核心链接库**：
  - **图形与界面**：`d3d11.lib`、`d3dcompiler.lib`、`dxgi.lib`、`D3DX11.lib`、`freetype.lib`
  - **DMA 读取**：`leechcore.lib`、`vmm.lib`
  - **物理引擎**：`PhysX_64.lib`、`PhysXCommon_64.lib`、`PhysXFoundation_64.lib`、`PhysXCooking_64.lib`、`PhysXExtensions_static_64.lib`
  - **系统与网络**：`ws2_32.lib`、`SetupAPI.lib`、`DbgHelp.lib`、`Crypt32.lib`、`wldap32.lib`
- **环境路径注意点**：`Release|x64` 中硬编码了本地 DirectX SDK 路径（`C:\Program Files (x86)\Microsoft DirectX SDK (June 2010)`）和本地 FreeType 路径（`C:\Program Files (x86)\Microsoft Visual Studio\freetype`），且 `Debug|x64` 未同步配置这些包含/库目录。
