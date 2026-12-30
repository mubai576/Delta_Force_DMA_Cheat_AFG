# ATK 驱动适配

本目录说明 AFG 如何通过 `D:\Project\driver\ATKF1` 提供的新版 ATK 驱动栈读取游戏内存。AFG 现在只支持 ATK 读取后端，交互页面提供本地命名管道、远程 QUIC、L2（Npcap）与本地鉴权 VMCALL 四种模式。

## 架构

ATK 内核驱动只暴露物理内存访问与生命周期接口，不直接提供进程虚拟地址读取和模块枚举。因此适配复用已有的 MemProcFS/VMM 层：

```text
x64\Release\*.exe
  -> vmm.dll / leechcore.dll
  -> leechcore_device_atk.dll   (ATK 的 LeechCore 设备适配器)
  -> ATK.dll                    (ATK 用户态统一 C API：Pipe / MsQuic / L2)
  -> ATKd.exe                   (本地/远程代理：命名管道、QUIC 或 L2 以太网)
  -> \Device\ATK                (ATK.sys / ATK.net.sys 统一驱动)
```

本地、QUIC 与 L2 是 AFG 到 `ATKd.exe` 的客户端通道。VMCALL 模式保留本地 ATKd 管理会话，但 AFG 的 HID、Screen Guard、应用保护、线程上下文/探针/捕获与主数据面（虚拟/物理读取、scatter 与 `READ_CHAIN`）通过 `ATK.dll` 的 `ATKConnectVmExit` 导出直接向驱动发鉴权 VMCALL/VMEXIT；`leechcore_device_atk.dll` 也会识别 `atk://transport=vmcall` 并使用同一导出，因此 VMM/LeechCore 的进程/模块/DTB、注册表、符号及物理读取同样不再经过 ATKd 管道。VT/EPT、`VmExitAuthToken`、会话权限和 ATKd 进程生命周期仍由 ATKd 管理。

VMM 通过 ATK 适配器获得物理内存后，进程枚举、DTB/CR3、模块基址、键盘状态和符号等元数据路径复用 MemProcFS 层；VMCALL 模式下适配器本身用 `ATKConnectVmExit` 提供底层物理读取，AFG 主数据面另外直接用同一导出发 `READ_CHAIN` / `READ_PHYS` VM-Exit，两条路径都不会回退到 ATKd IOCTL。旧 `SjzCoord` / `IntelLocal` / `DMA` 后端已移除。

## 运行前准备

1. 在目标机上构建并加载新版 ATK 驱动（参考 `D:\Project\driver\ATKF1\docs\OPERATIONS.md`）：
   - 普通物理内存后端：`ATK.sys` 作为服务 `ATK` 加载，设备 `\Device\ATK`，默认 VT 关闭；
   - L2 网络模式：安装 `ATK.net.sys`（单 `.sys` NDIS LWF，服务名 `ATK`，设备仍为 `\Device\ATK`）；或者使用 Npcap 作为 L2 发包后端，不依赖独立的 LWF 驱动。
2. 启动 `ATKd.exe`（默认监听命名管道 `\\.\pipe\ATK_Control_v1`；需要远程 QUIC 时可运行 `ATKd.exe --quic --quic-bind 0.0.0.0 --quic-port 8443`，首次连接需在 TUI 中批准或启动时加 `--quic-auto-approve`）。选择 AFG 的 VMCALL 模式前，请先启动 ATKd 并在其中启用 VT/VMEXIT；AFG 不会启动或重启代理。ATKd 的 `--transport` 只决定 ATKd 自己及 LeechCore 数据面使用 IOCTL 还是 VM-Exit。
3. 将以下 ATK 运行库复制到可执行文件同目录（`x64\Release`）：
   - `ATK.dll`
   - `leechcore_device_atk.dll`
   - `msquic.dll`（QUIC 模式需要）

   可使用同步脚本：

   ```powershell
   powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Driver\ATKF1\Sync-AtkRuntime.ps1
   ```

   脚本同时会清理旧的 `atkf1.dll` / `leechcore_device_atkf1.dll` 残留。
4. 保持 `vmm.dll` / `leechcore.dll` 与可执行文件同目录（打包目录中已有，版本为 LeechCore 2.23.5 / VMM 5.19.5）。
5. 使用 L2-Npcap 模式时，本机需安装 Npcap（建议勾选 WinPcap API 兼容）以提供 `%SystemRoot%\System32\Npcap\wpcap.dll`（或可在 DLL 搜索路径中找到 `wpcap.dll`）。在选择 L2 模式或设备串显式指定 `backend=npcap` 时，AFG 会先检查 `wpcap.dll`；若缺失会自动寻找本地 `npcap*.exe`（`AFG_NPCAP_INSTALLER` / exe 同目录 / 当前目录）或从 `npcap.com` 下载官方安装包，校验 Authenticode 签名后自动以 `/winpcap_mode=yes` 启动安装并等待完成（官方免费版安装包不支持静默 `/S`，会弹出安装向导需点击完成；OEM 安装包可设置环境变量 `AFG_NPCAP_SILENT=1` 启用静默安装）。

## 启动方式与交互流程

```powershell
$exe = (Get-ChildItem -File .\x64\Release\*.exe |
        Where-Object { $_.Name -notmatch 'Test' } |
        Select-Object -First 1).FullName

# 无配置时显示 ATK 模式选择页面（1 本地 / 2 QUIC / 3 L2 / 4 VMCALL）
& $exe

# 命令行直接指定模式或设备串
& $exe --backend local
& $exe --backend quic
& $exe --backend l2
& $exe --backend vmcall
& $exe --backend vmexit
& $exe --backend atk --probe
& $exe --backend atk --atk-device "atk://quic=192.168.1.100:8443"
& $exe --backend atk --atk-device "atk://quic=192.168.1.100:8443,id=afg-client,name=AFG"
& $exe --backend atk --atk-device "atk://l2=auto,backend=npcap"
& $exe --backend atk --atk-device "atk://l2=02:00:00:00:00:01,if=0,backend=npcap"
& $exe --backend atk --atk-device "atk://transport=vmcall"
```

交互规则：

- 驱动选择页面提供 4 个选项：`1` 本地模式、`2` QUIC 模式、`3` L2 模式、`4` VMCALL 模式。
- 若 `Backend.ini` 中已有保存的当前配置，启动时会先尝试直接连接；连接失败则显示驱动选择页面。
- 选择某个模式时，如果该模式已有保存配置则直接连接；没有配置时提示输入设备串/地址。
- VMCALL 模式使用固定设备串 `atk://transport=vmcall`。AFG 连接已有的本地 ATKd，由 ATKd 管理 VT/Token；连接后先执行鉴权 VMCALL PING，成功后把功能执行切换为直接鉴权 VMCALL/VMEXIT。
- 连接成功后自动将模式与设备串保存到 `Backend.ini`；连接失败会打印错误并返回驱动选择页面。
- 旧的 `--backend atkf1` / `--atkf1-device` 仍可作为别名使用。

### 使用 Backend.ini 配置

项目根目录和 `x64\Release` 提供 `Backend.ini` 模板。配置键如下：

```ini
Backend=atk
AtkMode=quic
AtkLocal=atk
AtkQuic=atk://quic=192.168.1.100:8443
AtkL2=atk://l2=auto,backend=npcap
AtkVmcall=atk://transport=vmcall
AtkDevice=atk://quic=192.168.1.100:8443
```

- `AtkMode=`：`local | quic | l2 | vmcall`，当前选中的模式；
- `AtkLocal=` / `AtkQuic=` / `AtkL2=` / `AtkVmcall=`：各模式保存的设备串；
- `AtkDevice=`：兼容键，保留最近一次成功连接的设备串；
- 兼容旧键 `Atkf1Device=` 与旧值 `Backend=atkf1`；旧的 `Backend=sjz|local|dma` 会报错拒绝；
- 命令行 `--backend` / `--atk-device` 始终优先于 `Backend.ini`。

### 设备串参数

`--atk-device` 只接受以 `atk` 开头的 LeechCore 设备字符串（`atk`、`atk:...`、`atk/...`、`atk://...`），长度必须小于 260 字节，且不含控制字符。旧 `atkf1` 设备串前缀会被拒绝；`--backend atkf1` 映射到新的 ATK 后端，旧键 `Atkf1Device=` 等于 `AtkDevice=`，但设备串值本身仍需改写为 `atk` 前缀。

| 参数 | 说明 |
|---|---|
| `quic=<host:port>` / `host=<host>` | 连接远端 `ATKd.exe` 的 QUIC 端口（MsQuic / TLS 1.3 / UDP） |
| `target=<目标>` | 远端转发目标；省略或为 `atk` 表示直连 ATK 驱动，也可转发到 `fpga` 或内存转储文件 |
| `id=<ClientId>` / `name=<名称>` | QUIC 客户端身份 / 显示名 |
| `thumbprint=<40位SHA1>` | 校验服务端证书指纹 |
| `timeout=<ms>` / `approve_timeout=<ms>` | 连接超时 / 远程审批等待超时 |
| `l2=<auto\|MAC>` | 启用 L2 以太网通道；`auto` 自动发现，或指定目标 MAC |
| `backend=<auto\|lwf\|npcap>` | L2 发包后端；`npcap` 使用 Npcap `wpcap.dll`，`lwf` 使用 `ATK.net.sys`，`auto` 自动选择 |
| `if=<编号>` | 指定网卡编号（Npcap/L2 接口索引，按驱动约定） |
| `ethertype=<0x....>` | L2 EtherType，默认由驱动决定 |
| `retries=<次数>` / `auth=<0/1>` / `token=<64位hex>` | L2 重试、SipHash 鉴权开关与 token |
| `transport=vmcall` / `transport=vmexit` | 选择 VMCALL 功能直调模式；AFG 与 `leechcore_device_atk.dll` 均调用 `ATKConnectVmExit`，VMM/LeechCore 与主数据面的内存读取都走 VMCALL/VMEXIT，只有会话管理与 ATKd 生命周期仍经本地命名管道 |

L2 设备串必须包含 `l2=` 参数；仅写 `atk://l2`（无 `=`）不会启用 L2。

## 会话权限与安全能力

内存读取链路本身不调用 `ATKWrite*` / `ATKScatterWrite*`，默认只需读权限。`leechcore_device_atk.dll` 会依据会话权限设置 LeechCore 的 `fWritable`，VMM 仍可正常完成全部读取与 scatter。

ATK 安全能力由独立 ATK 会话自动协调，不再提供单独的“ATK 安全”页面：

- **HID 设备输入与监听**：在外设页的“选择输入设备”中选择 ATK HID 即可启用，无额外参数。`ATKInputEnable/Disable/Clear/QueryStatus/Submit` 将相对鼠标位移与左键事件混入物理鼠键回调，内部使用固定默认配置。AimBot 严格按所选设备输出；只有选择 ATK HID 且注入就绪时才走 ATK HID，否则回退本地 SendInput，不会自动抢占 KmBox。该混入是纯搭载模式，注入事件只在真实鼠键回调到达时送出，手完全静止时不会生效。AFG 提交移动和按键时附带 `RESET_SMOOTH`，按键释放使用无限 TTL，提交路径与协调线程互斥。同一 Hook 还通过 `LISTEN_KEYBOARD` / `LISTEN_MOUSE_BUTTON` 把物理鼠键事件发布到 R3 共享视图；AFG 在本地与 VMCALL 模式下始终启用该监听（与 HID 输出选择解耦），未选择 HID 时走全调用者监听且不提交合成事件。
- **环形事件总线**：`Platform/Atk/AtkEventBus.*` 在进程内只创建一个 `ATK_EVENT_HUB`，一次注册 `INPUT|CAPTURE|PROBE`；VMCALL 模式复用 `atk_vmexit` 的鉴权客户端，不产生 ATKd IOCTL。热键读取 `ATKEventHubReadInputState` 的共享 `InputListenState` 位图（含鼠键），不再扫描 `gafAsyncKeyState`。`CAPTURE`/`PROBE` 事件仅作唤醒信号，完整记录仍由 `ATKCapturePoll` 按 `EventSeq` 拉取。QUIC/L2 不注册共享视图，捕获与热键保持原有轮询路径。
- **反截图 / Screen Guard**：系统页保留一个默认开启且不写入配置文件的“反截图”开关。`ATKScreenProtectWindow` 把 AFG 覆盖层窗口绑定为 `WDA_EXCLUDEFROMCAPTURE`，`ATKScreenClearWindows` 负责撤销；捕获亲和性、篡改拒绝、所有者策略与 MPO 模式使用固定默认值，不再暴露参数。该路径不调用仅允许本地会话的 `ATKScreenGuardArm/Disarm`。
- **应用保护**：固定默认开启，不提供 GUI 参数或配置项。`ATKProtectEnableHooks/DisableHooks`、`ATKProtectAddProcess/RemoveProcess`、`ATKProtectClear/QueryStatus` 保护 AFG 当前进程，采用默认四个内核 Hook、打开/读取拦截、查询隐藏与主模块 Execute-Only。该 API 由新版 `ATKd.exe` 转发 `ATK_OP_PROTECT_CTRL/STATUS`，对应 `ATK.dll` 的 `ATKProtect*` 导出。

本地模式会在连接后申请写/Hook 权限并自动请求已连接的本地 ATKd 管理 VT；VMCALL 模式同样保留本地 ATKd 会话与权限管理，但 HID、Screen Guard、应用保护及线程/捕获/链式读取由 AFG 直接 VMCALL 执行，直调本身不会启用 VT。QUIC 模式连接时请求读/写/Hook 权限，VT 由远端 `ATKd.exe` 管理。HID、应用保护以及 Screen Guard 的 VT 保护面依赖 VT；L2 模式不支持这些能力。反截图默认开启，可在系统页关闭；应用保护固定开启，可能影响外部调试、注入或读取工具。

VMCALL 仅适用于本机 Intel VT-x/EPT 环境。AFG 不会终止或重启已有 `ATKd.exe` / `ATKAgent`；它会复用现有会话并读取驱动已发布的 Token。ATKd 不必运行在 `--transport vmexit` 才能让 AFG 功能直调工作；该参数只控制 ATKd 自己的驱动请求。VMCALL 模式下，AFG 主数据面与 LeechCore/VMM 适配器都已通过 `ATKConnectVmExit` 直连 VM-Exit，失败时不会回退 IOCTL；ATKd 面板上的 IOCTL/VM-Exit 计数只反映 ATKd 自身的会话管理与 `--transport` 流量，AFG 与 VMM 的读取不会计入其中。

`Config.ini` 只保存外设页的 `输入设备` 选择，不再写入 `ATK_HID_*`、`ATK_Screen_*`、`ATK_Protect_*` 或 `ATK_AutoEnableVT`。旧配置键会被忽略并在下次保存时移除。运行库更新后至少需要同步新版 `ATK.dll`、`ATKd.exe` 与 `msquic.dll`；只替换 `ATK.dll` 而保留旧 `ATKd.exe` 时，应用保护命令会因代理未转发 `ATK_WCMD_PROTECT_CTRL/STATUS` 而失败。

## 排错

- `failed to load ATK.dll` / `leechcore_device_atk.dll` / `msquic.dll`：缺少 `x64\Release` 下的新版 ATK 运行库，或位数/目录不对；可运行 `Driver\ATKF1\Sync-AtkRuntime.ps1` 重新同步。
- `ATK.dll 缺少最新 HID/Screen Guard/应用保护 API`：运行库版本过旧；重新构建 ATK 并运行同步脚本。若 HID 提示“Hook 未就绪”，检查目标机鼠键类驱动是否存在、VT 是否启用以及是否被安全软件拦截。
- 应用保护返回“未找到命令/协议错误”：`ATKd.exe` 仍是旧版本，需同时替换代理与 DLL，然后重启 `ATKd.exe` 和 AFG。
- `failed to load wpcap.dll`（或提示安装 Npcap）：L2 设备串使用了 `backend=npcap`，但系统未安装 Npcap 或 `wpcap.dll` 不在 `%SystemRoot%\System32\Npcap\` 与 DLL 搜索路径中。选择 L2 模式时 AFG 会自动下载并启动 Npcap 安装程序；若自动安装失败，请检查网络/管理员权限并手动安装 Npcap，或在本地放置 `npcap*.exe`（也可用 `AFG_NPCAP_INSTALLER` 指定路径）。
- `设备连接失败`：确认 `ATKd.exe` 正在运行且以管理员/`LocalSystem` 身份连接了 `\Device\ATK`；先用 `ATK-cli.exe query` 检查驱动是否 `READY`。旧 `atkf1d.exe` / `\Device\Atkf1` 驱动已不再匹配。
- VMCALL 模式报 ATKd 连接失败：先启动 `ATKd.exe` 或 `ATKAgent` 服务；AFG 不会自行启动或重启代理。
- VMCALL 模式报“VT/EPT 尚未启用”、缺少 `VmExitAuthToken` 或 VM-Exit 不受支持：确认 CPU 支持 Intel VT-x/EPT、BIOS 虚拟化已开启、当前进程具有管理员权限，并在 ATKd 中启用 VT/VMEXIT；驱动需支持 `ATK_CAP_VMEXIT_COMM`。ATKd 以 `--transport vmexit` 启动时无法在 VT 尚未启用、Token 尚未生成时完成冷启动。
- QUIC 模式连接超时：首次连接需在 `ATKd` 界面批准（或使用 `--quic-auto-approve`）；检查防火墙 UDP 端口、`thumbprint` 与 `msquic.dll`。
- L2 模式无响应：确认本机已安装 Npcap 与目标网卡已启用；检查 `if=` 编号、目标 MAC、`ethertype` 和 `backend=npcap` 拼写。
- 不要用 ATK 发行包里的旧 `leechcore.dll` 覆盖本项目的 `leechcore.dll`；两者同为 2.23.5 系列，本项目目录中的版本已与 `VMM.dll` 匹配。

## 离线测试

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\RunAtkBackendTests.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\RunBackendConfigTests.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\RunAtkChainTests.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\RunAtkThreadXStateTests.ps1
```
