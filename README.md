# AFG 项目说明

AFG 是一个面向《三角洲行动》客户端（`DeltaForceClient-Win64-Shipping.exe`）的 Windows x64 C++ 工程，使用 Visual Studio（`v143` / C++17 / x64）构建，通过内存读取、运行时数据采集、数据建模、DirectX 11 + ImGui 覆盖层和外部输入设备接口完成数据可视化与控制。

## 主要模块

| 模块 | 职责 |
|---|---|
| `Memory/` | 内存访问后端、设备协议、批量读取、进程/模块信息与键盘状态读取 |
| `Read/` | 游戏世界与对象采集、坐标解析、相机、容器与地图数据刷新线程 |
| `Update/` | 游戏数据结构、对象模型、属性与快照更新 |
| `AimBot/` | 目标筛选、弹道预测与输入控制 |
| `Draw/` | DirectX 11 + ImGui 覆盖层绘制与界面标记 |
| `Menu/` | 配置菜单与可视化控件 |
| `ImguiBase/` | ImGui 与 DirectX 11 初始化封装 |
| `RTModel/` | 模型资源、场景与可见性计算 |
| `Function/` | 配置读写、日志、名称池、坐标转换、菜单工具与物品/武器数据 |
| `Radar/` | 外部地图/位置数据推送与二维码生成 |
| `Server/` | C++ 网页雷达服务端（WebSocket 推送接收 + HTTP 前端托管 + 房间隔离） |
| `web/` | 网页雷达前端静态资源，以及桌面/网页共用的 `web/avatars/` 干员头像 |
| `KmBox/` | KmBox Net 与 BPro 输入设备封装 |
| `Platform/Atk/` | ATK 最新 HID 输入、Screen Guard 反截图与应用保护运行时 |
| `Driver/` | ATK 适配说明与运行库同步脚本 |
| `UE4Math/` | 向量、矩阵、四元数、旋转与变换数学类型 |

## 读取后端

仓库现在只支持 **ATK** 读取后端；启动时在交互页面选择四种 ATK 连接模式之一：

| 模式 | 菜单 | 说明 |
|---|---|---|
| 本地模式 | `1` | `atk`（命名管道 `\\.\pipe\ATK_Control_v1`），需先运行 `ATKd.exe` |
| QUIC 模式 | `2` | `atk://quic=HOST:PORT`，远程 `ATKd.exe`，需要 `msquic.dll` |
| L2 模式 | `3` | `atk://l2=<auto\|MAC>,backend=npcap`，以太网/Npcap（选择 L2 时自动检查并按需下载安装 Npcap） |
| VMCALL 模式 | `4` | `atk://transport=vmcall`，保留本机 `ATKd.exe` 管理会话；AFG 的 HID、Screen Guard、应用保护、线程/捕获/探针与链式读取，以及 `leechcore_device_atk.dll` 的 VMM/LeechCore 物理读取都直接走 `ATKConnectVmExit` 鉴权 VM-Exit |

已移除 `SjzCoord`、`IntelLocal`、`DMA` 后端。`Backend.ini` 会保存成功连接的模式与设备串；下次启动若有保存配置会直接连接，连接失败则显示驱动选择页面；没有配置时会提示输入，连接成功后自动保存。命令行 `--backend atk|local|quic|l2|vmcall`、`--atk-device <spec>` 与 `--probe` 仍可用，`vmexit` 可作为 `vmcall` 别名。详见 [docs/BACKENDS.md](docs/BACKENDS.md)。

“瞄准与外设 → 外设与模型”通过“选择输入设备”在 KmBox-NET、KmBox-Bpro 串口和 ATK HID 之间切换；HID 模式没有额外参数，AimBot 严格按所选设备输出，设备未就绪时沿用本地 SendInput 回退。系统页只保留一个不持久化的“反截图”开关（默认开启）；应用保护固定默认开启，ATK 安全会话自动协调，两者均不提供界面参数或配置项。本地模式连接后会自动请求 `ATKd.exe` 启用 VT；VMCALL 模式仍由 `ATKd.exe` 管理 VT/EPT、会话与 `VmExitAuthToken`，AFG 与 `leechcore_device_atk.dll` 都通过 `ATKConnectVmExit` 直接执行 VMCALL/VMEXIT；QUIC 的 VT 由远端 `ATKd.exe` 管理；L2 不支持这些能力。运行目录必须使用同时包含 `ATKInput*`、`ATKScreen*`、`ATKProtect*` 与 `ATKConnectVmExit` 导出的最新 `ATK.dll`、能转发应用保护命令的 `ATKd.exe`、新版 `leechcore_device_atk.dll`，以及支持 VM-Exit 通道的新版 `ATK.sys`。

本地与 VMCALL 模式下，AFG 还会启动进程内唯一的 ATK EventHub 消费者：通过鉴权 VMCALL/VMEXIT（本地模式走命名管道）一次性注册输入、捕获与探针共享视图。物理鼠键热键由 ATK 驱动的 HID 监听（`ATKInputEnable` 的 `LISTEN_KEYBOARD` / `LISTEN_MOUSE_BUTTON` 位）实时更新共享 `InputListenState`，`c_keys::IsKeyDown` 直接读取该位图，不再扫描 `win32k`/`gafAsyncKeyState`，也不再启动远程按键轮询线程。热键监听与 HID 输出解耦：未选择 ATK HID 时仍会安装仅监听的 Hook（全调用者模式），但不会提交任何合成输入。`CAPTURE`/`PROBE` 事件只用于立即唤醒对应线程，完整捕获记录仍由 `ATKCapturePoll` 按 `EventSeq` 拉取。QUIC/L2 不提供 R3 共享视图，继续沿用原有轮询路径。

## 构建

依赖与构建环境准备见 [docs/BUILD_ENV.md](docs/BUILD_ENV.md)。

```powershell
$msbuild = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe"
$sln = (Get-ChildItem -File *.sln | Select-Object -First 1).FullName
& $msbuild $sln -p:Configuration=Release -p:Platform=x64 -m
```

构建产物位于 `x64\Release\`。运行目录需准备与工程配置匹配的运行时 DLL（`vmm.dll`、`leechcore.dll`、`freetype.dll`、`qrencode.dll`、`libz.dll`、PhysX 相关 DLL 等）。使用 ATK 后端时还需按 [Driver/ATKF1/README.md](Driver/ATKF1/README.md) 准备 `ATK.dll` / `ATKd.exe` / `leechcore_device_atk.dll` / `msquic.dll` 等运行库（L2-Npcap 另需 Npcap `wpcap.dll`）。

## 运行

```powershell
$exe = (Get-ChildItem -File .\x64\Release\*.exe |
        Where-Object { $_.Name -notmatch 'Test' } |
        Select-Object -First 1).FullName

& $exe                       # 无配置时显示 ATK 模式选择页面
& $exe --backend local       # 直接用 ATK 本地管道模式连接
& $exe --backend quic        # 使用已保存的 QUIC 配置或提示输入
& $exe --backend vmcall      # 连接本地 ATKd，并以鉴权 VMCALL 执行功能
& $exe --backend atk --probe # 仅探测 ATK 设备后退出
& $exe --log-level debug     # 指定日志级别
```

`Backend.ini` 自动保存 `AtkMode=`、`AtkLocal=`、`AtkQuic=`、`AtkL2=`、`AtkVmcall=` 与兼容键 `AtkDevice=`；命令行参数优先于配置文件。旧 `Atkf1Device=` / `Backend=atkf1` 仍兼容，旧 `sjz`/`local`/`dma` 后端值会被拒绝。

## 启动流程

1. 解析命令行参数、`Backend.ini` 与日志级别。
2. 提升进程完整性级别并启用调试权限。
3. 选择 ATK 模式并连接设备；若配置已保存则直接连接，失败时返回驱动选择页面，连接成功后保存配置。
4. 查找目标进程 PID 与模块基址；等待期间刷新配置与必要状态。
5. 初始化键盘状态、相机/屏幕信息与运行时模型。
6. 启动采集、坐标、相机、容器、模式切换、目标控制、地图推送与 CR3 等后台线程。
7. 进入 ImGui/DirectX 11 覆盖层主循环，同时由 ATK 安全协调线程自动管理 HID 监听、系统页反截图开关与默认应用保护；退出时通知并回收全部工作线程，再同步清理这些能力。

## 测试

测试源码与脚本位于 `tests/`，脚本会在 `tests/build/` 下生成测试二进制：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\RunLoggerTests.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\RunPositionReaderTests.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\RunAtkBackendTests.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\RunAtkFeatureSettingsTests.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\RunAtkEventBusTests.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\RunRadarRoomTests.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\RunRadarServerTests.ps1
```

其余脚本（`RunAtkChainTests.ps1`、`RunAtkThreadXStateTests.ps1`、`RunBackendConfigTests.ps1`、`RunDeadBodyTypeTests.ps1`、`RunExactReaderTests.ps1`、`RunNamePoolTests.ps1`、`RunPlayerArmorDisplayTests.ps1`、`RunPlayerArmorImGuiTests.ps1`）覆盖对应模块。部分脚本优先使用 `clang++`，不可用时自动回退到 MSVC。

## 文档索引

| 文档 | 内容 |
|---|---|
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | 当前系统架构基线、线程模型、端到端数据流、状态所有权与重构影响面 |
| [docs/TARGET_ARCHITECTURE.md](docs/TARGET_ARCHITECTURE.md) | 目标架构提案：统一观测数据面、改造后的项目结构与迁移路径 |
| [docs/REFACTOR_PLAN.md](docs/REFACTOR_PLAN.md) | 架构重构分阶段计划、里程碑、验收门槛与回滚规则 |
| [docs/REFACTOR_STATUS.md](docs/REFACTOR_STATUS.md) | 已落地的重构切片、验证证据、设备待验收项与下一阶段入口 |
| [docs/PROJECT_STRUCTURE.md](docs/PROJECT_STRUCTURE.md) | 目录结构、线程模型、锁与并发布局 |
| [docs/BUILD_ENV.md](docs/BUILD_ENV.md) | 编译工具链、第三方依赖与运行时文件 |
| [docs/BACKENDS.md](docs/BACKENDS.md) | ATK 四种模式、VMCALL 功能直调边界、配置保存与交互流程 |
| [docs/LOGGING.md](docs/LOGGING.md) | 日志级别、输出格式与接入规范 |
| [docs/SERVER_RADAR_ROOM.md](docs/SERVER_RADAR_ROOM.md) | 服务端雷达房间号、构建运行与分区协议 |
| [Driver/ATKF1/README.md](Driver/ATKF1/README.md) | ATK 驱动适配、QUIC/L2 通道、运行库同步与排错 |

## 配置文件

| 文件 | 用途 |
|---|---|
| `Config.ini` | 绘制、显示、颜色、距离、物品与日志级别等运行配置 |
| `WeaponConfig.ini` | 武器相关参数配置 |
| `Backend.ini` | ATK 模式选择与设备串配置（连接成功后自动保存） |
| `Draw.json` | 绘制相关 JSON 配置 |
| `weapon_configs.txt` | 武器配置补充数据 |
