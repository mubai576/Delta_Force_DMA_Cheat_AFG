# 读取后端与配置

## 唯一后端：ATK

仓库现在只支持 **ATK** 读取后端（`--backend atk`，旧别名 `--backend atkf1` 仍兼容）。ATK 内核驱动只暴露物理内存访问与生命周期接口，AFG 经 MemProcFS / VMM 接入：

```text
AFG-Cheat-SJZ.exe
  -> vmm.dll / leechcore.dll
  -> leechcore_device_atk.dll
  -> ATK.dll
  -> ATKd.exe  (本地命名管道 / QUIC / L2)
  -> \Device\ATK  (ATK.sys / ATK.net.sys)
```

AFG 的会话管理始终经 `ATK.dll -> ATKd.exe`：本地、QUIC 和 L2 决定 AFG 如何连接 ATKd，不改变 ATKd 对 VT/EPT、会话权限、`VmExitAuthToken` 和进程生命周期的所有权。

VMCALL 模式保留本地 ATKd 管理会话，但 AFG 的功能执行通过 `ATK.dll` 的 `ATKConnectVmExit` 导出直接向 `ATK.sys` 发鉴权 VMCALL/VMEXIT。直接路径覆盖 HID、Screen Guard、应用保护、线程上下文/探针/捕获，以及 AFG 的主数据面（虚拟/物理读取、scatter 与 `READ_CHAIN`）。`leechcore_device_atk.dll` 同样识别 `atk://transport=vmcall`，其 LeechCore/VMM 物理读取也使用 `ATKConnectVmExit`；因此进程/模块/DTB、注册表与符号等 VMM 元数据的底层读取不再经 ATKd 管道。ATKd 仅保留会话、权限与 VT/EPT 生命周期管理。

已移除的旧后端：`SjzCoord`（`--backend sjz`）、`IntelLocal`（`--backend local` 旧 vt_hook 驱动）、`DMA`（FPGA）。`Backend.ini` 中出现这些旧 `Backend=` 值会直接报错提示。

ATK 在交互菜单中提供四种连接模式：

| 模式 | 菜单 | 设备串 | 说明 |
|---|---|---|---|
| 本地模式 | `1` | `atk` | 默认命名管道 `\\.\pipe\ATK_Control_v1`，需先启动 `ATKd.exe` |
| QUIC 模式 | `2` | `atk://quic=HOST:PORT[,...]` | 远程 `ATKd.exe`，MsQuic / TLS 1.3 / UDP，需要 `msquic.dll` |
| L2 模式 | `3` | `atk://l2=<auto\|MAC>,backend=npcap[,...]` | 以太网通道，默认通过 Npcap `wpcap.dll` 发包；选择 L2 时自动检查并按需下载安装 Npcap |
| VMCALL 模式 | `4` | `atk://transport=vmcall` | 保留本地 ATKd 管理会话；AFG 功能 API、线程/捕获/探针与链式读取直调鉴权 VMCALL VM-Exit |

也可以使用命令行非交互指定：

```powershell
$exe = (Get-ChildItem -File .\x64\Release\*.exe | Where-Object { $_.Name -notmatch 'Test' } | Select-Object -First 1).FullName
& $exe --backend local
& $exe --backend quic
& $exe --backend l2
& $exe --backend vmcall
& $exe --backend vmexit
& $exe --backend atk --atk-device "atk://quic=192.168.1.100:8443"
& $exe --backend atk --atk-device "atk://l2=auto,backend=npcap"
& $exe --backend atk --atk-device "atk://transport=vmcall"
& $exe --backend atk --probe
```

## 启动流程与配置保存

1. 命令行参数 `--backend` / `--atk-device` 优先于 `Backend.ini`。
2. 没有命令行覆盖时，从当前工作目录读取 `Backend.ini`（不存在则尝试可执行文件同目录）。
3. 如果配置中存在已保存的模式与设备串（`AtkMode=` + 对应模式设备串，或兼容键 `AtkDevice=`），启动时直接连接；连接失败则进入驱动选择页面。
4. 驱动选择页面提供 4 个 ATK 模式。若该模式已有保存配置则直接连接；没有配置时提示输入，VMCALL 模式直接使用规范设备串。
5. VMCALL 模式连接本地 ATKd 并读取驱动发布的 `VmExitAuthToken`，随后执行鉴权 VMCALL PING 与数据面自检（`GET_MEMMAP` -> `READ_PHYS` -> `READ_CHAIN`）；任一步失败都会拒绝保存连接并返回驱动选择页面。AFG 不会启动、重启或接管 ATKd，也不会通过直接 IOCTL 启用 VT。
6. 连接成功后自动把所选模式、设备串及兼容键写入 `Backend.ini`（`AtkMode=`、`AtkLocal=`、`AtkQuic=`、`AtkL2=`、`AtkVmcall=`、`AtkDevice=`）。连接失败则记录错误并返回驱动选择页面。
7. `--probe` 只做设备连接与 VMCALL 数据面自检后退出，不进入采集与界面。

`Backend.ini` 示例：

```ini
Backend=atk
AtkMode=quic
AtkLocal=atk
AtkQuic=atk://quic=192.168.1.100:8443
AtkL2=atk://l2=auto,backend=npcap
AtkVmcall=atk://transport=vmcall
AtkDevice=atk://quic=192.168.1.100:8443
```

兼容旧键：`Backend=atkf1`、`Atkf1Device=`、`--backend atkf1`、`--atkf1-device`。旧 `Backend=sjz|local|dma` 不再接受。

## VMCALL 接入

这里的“VMCALL”是 AFG 功能执行的直调通道，不是 AFG 接管 ATKd。职责边界如下：

| 范围 | 实际路径 | 管理/执行归属 |
|---|---|---|
| 会话、权限、VT/EPT、Token | AFG <-> `ATK.dll` <-> `ATKd.exe` | ATKd |
| HID、Screen Guard、应用保护 | AFG -> VMCALL/VMEXIT -> `ATK.sys` | AFG 执行，ATKd 提供已启用状态与 Token |
| 线程上下文、探针、捕获、`READ_CHAIN` | AFG -> VMCALL/VMEXIT -> `ATK.sys` | AFG 执行，ATKd 提供已启用状态与 Token |
| 虚拟/物理内存读取、scatter、链式读取 | AFG -> VMCALL/VMEXIT -> `ATK.sys` | AFG 执行；失败直接报错，不回落 ATKd |
| 进程/模块/DTB/注册表/符号等元数据 | AFG -> VMM -> LeechCore -> `leechcore_device_atk.dll` -> `ATK.dll` (`ATKConnectVmExit`) | AFG/VMM 通过 VMEXIT 执行，ATKd 仅管理 Token 与 VT |

直接客户端只接受功能 opcode，并明确拒绝 `ATK_OP_ADMIN_LIFECYCLE`；它不会启用 VT、生成 Token、启动 ATKd 或在失败时静默回退 IOCTL。

主数据面在 VMCALL 模式下只有一条通道：`mem::Read*` / `mem::scatter*` / `ReadBatchChecked` 全部映射为 `READ_CHAIN`，物理读取映射为 `READ_PHYS`。`READ_CHAIN` 的 VMEXIT ABI 上限为单批 64 项、总 hops 128、总字节 64 KB，AFG 会按该预算自动拆批；任何一步失败都会清零输出并返回失败。VMM/LeechCore 的底层物理读取经适配器走同一 `ATKConnectVmExit` 导出。因此 AFG 的读取和 VMM 元数据查询都不会出现在 ATKd 面板的 IOCTL 调用计数中；面板上仍可能看到的是 ATKd 自身的会话管理与启动流量。

VMCALL 模式要求：

- 本机为支持 Intel VT-x/EPT 的 Intel 平台，并已加载包含 `ATK_CAP_VMEXIT_COMM` 与鉴权 VM-Exit 通道的新版 `ATK.sys`；
- 当前进程以管理员身份运行；
- 本机已有运行中的 `ATKd.exe` 或 `ATKAgent` 服务监听 `\\.\pipe\ATK_Control_v1`；
- ATKd 已启用 ATK VT/VMEXIT，驱动已发布非零 `HKLM\SOFTWARE\ATK\Runtime\VmExitAuthToken`；
- `ATK.dll` 与 `ATKd.exe` 版本匹配。

AFG 连接 ATKd 后只读取已发布的 Token 并执行功能调用。菜单中的“连接后请求本地 ATKd 启用 VT”仍通过 `ATK.dll` 向已连接的本地 ATKd 发出生命周期请求，由 ATKd 决定如何管理驱动；AFG 不直接发送 `VT_ENABLE`。

`ATKd.exe --transport` 只控制 ATKd 自己发往驱动的请求：

- 默认 `auto` 会先用 IOCTL；VT 尚未启用时可借此完成 `VT_ENABLE`，之后 AFG 的直接 VMCALL 即可使用；
- `--transport vmexit` 只能在 VT 已启用且 Token 已存在后使用，无法用 VMCALL 冷启动 VT；
- VMCALL 模式下 AFG 与 `leechcore_device_atk.dll` 都直接调用 `ATKConnectVmExit`，不要求 ATKd 本身运行在 `--transport vmexit`；该参数只控制 ATKd 自己的驱动请求。

若已有 `ATKd.exe` 或 `ATKAgent` 服务占用命名管道，AFG 会直接使用它，不会终止或重启。`ATKAgent` 服务使用 `auto` 不影响 AFG 的功能直调；只需确保该会话已启用 VT/VMEXIT 并发布 Token。

## ATK 安全能力

ATK 安全能力由 `Platform/Atk/AtkFeatureRuntime.*` 在独立 ATK 会话中异步协调。`Config.ini` 只保存外设页的 `输入设备` 选择；`ATK_HID_*`、`ATK_Screen_*`、`ATK_Protect_*` 和 `ATK_AutoEnableVT` 等旧配置不再写入，加载时忽略并在下次保存时移除：

- **HID 设备输入**：在“瞄准与外设 → 外设与模型”的“选择输入设备”中提供 ATK HID 模式，该模式没有可调参数。使用 `ATKInput*` 的 Enable/Disable/Clear/QueryStatus/Submit 系列，内部采用固定默认配置。AimBot 严格按所选设备输出：只有选择 ATK HID 且 HID 注入就绪时才走 `ATKInputSubmit`，否则沿用本地 SendInput 回退；选择 KmBox 时不会被自动抢占。提交路径与协调线程互斥而不是 `try_lock`，不会静默丢弃事件。ATK HID 是纯搭载混入：注入事件只在真实鼠键回调到达时混入，因此自瞄与扳机需要伴随物理鼠标输入才能生效；提交移动和按键时附带 `ATK_INPUT_EVT_FLAG_RESET_SMOOTH`，按键释放默认使用无限 TTL，防止释放事件过期导致游戏侧卡键。
- **环形事件总线与热键监听**：本地与 VMCALL 模式下 `Platform/Atk/AtkEventBus.*` 维护进程内唯一的 `ATK_EVENT_HUB`，经鉴权 VMCALL（本地为命名管道）一次性注册 `INPUT|CAPTURE|PROBE` 共享视图。`c_keys::InitKeyboard` 在 ATK 后端不再扫描 `win32k`/`win32kbase`/`win32ksgd` 的 `gafAsyncKeyState`，也不启动 `StartKeyPolling` 线程；`IsKeyDown` 直接查询共享 `InputListenState`。热键监听独立于 HID 注入：EventHub 后端始终以 `ENABLE_MOUSE|ENABLE_KEYBOARD|LISTEN_MOUSE_BUTTON|LISTEN_KEYBOARD` 安装 Hook，关闭 HID 注入时使用全调用者监听模式且不提交任何合成事件。`CAPTURE`/`PROBE` 记录只携带元数据并用于唤醒线程，完整捕获仍由 `ATKCapturePoll` 按 `EventSeq` 拉取；EventHub 不可用时捕获线程保持原有轮询间隔。QUIC/L2 不会注册共享视图，热键继续使用旧的 `gafAsyncKeyState` 轮询路径。
- **反截图 / Screen Guard**：系统页只提供一个默认开启且不写入配置文件的“反截图”开关。覆盖层创建后把 HWND 交给运行时，通过 `ATKScreenProtectWindow` 持续要求 `WDA_EXCLUDEFROMCAPTURE`；窗口销毁或关闭开关时调用 `ATKScreenClearWindows`。捕获亲和性锁定、篡改拒绝、所有者策略与 MPO 模式使用固定默认值，不再提供参数。
- **应用保护**：固定默认开启，不提供 GUI 参数或配置项。使用 `ATKProtectEnableHooks/DisableHooks`、`ATKProtectAddProcess/RemoveProcess`、`ATKProtectClear/QueryStatus` 保护 AFG 当前 PID，采用默认四个内核 Hook、打开/读取拦截、查询隐藏与主模块 Execute-Only。后台协调器回查真实状态，退出时同步清理。

本地模式会在连接后申请写/Hook 权限并自动请求 ATKd 启用 VT；VMCALL 模式同样保留本地 ATKd 会话与权限管理，但 HID、Screen Guard、应用保护、线程/捕获/链式读取以及 LeechCore 适配器都直接使用 `ATKConnectVmExit`，直调本身不会启用 VT。QUIC 使用读/写/Hook 权限并由远端 ATKd 管理 VT；L2 模式不支持这些能力。运行目录必须同时更新 `ATK.dll`、`ATKd.exe`、`leechcore_device_atk.dll` 和 `msquic.dll`，因为本地/QUIC 会话中的应用保护命令仍依赖代理转发 `ATK_WCMD_PROTECT_CTRL/STATUS`，VMCALL 直调也需要匹配的会话与 Token 管理版本。

## 线程模型与锁

- 工作线程：`GetData`（世界枚举）、`ScatterData`（角色/骨骼）、`ScatterCamera`（相机）、`ScatterBoxData`（容器/盒子）、`UpMode`、`AimThread`、地图线程、`CR3` 线程、RTModel 射线线程及 ATK 安全协调线程；`main.cpp` 退出时置 `g_exitRequested`、逐个 `join()`，并同步停止 ATK 安全协调器以撤销 HID、反截图与应用保护。
- `CamLock`（`shared_mutex`）保护 `GData::ACamera` / `GData::AMatrix`；`GameLock` 保护 `GData::Game`；`PlayerLock` 保护 `GData::LPlayere` / `LastWeapon*` / `LastBulletSpeed`；`MapLock` 保护地图几何字段；`Map::MapObj` / `MiniMapObj` / `DrawMap` 为原子变量。
- `开关.当前地图` 使用 `SafeString`（内部 `shared_mutex`），避免采集线程改写 `std::string` 时绘制/菜单线程读到已释放缓冲。

## 测试

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\RunAtkBackendTests.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\RunBackendConfigTests.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\RunAtkChainTests.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\RunAtkThreadXStateTests.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\RunAtkFeatureSettingsTests.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\RunAtkEventBusTests.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\RunPositionReaderTests.ps1
```

完整运行库准备、设备串参数与排错见 [Driver/ATKF1/README.md](../Driver/ATKF1/README.md)。
