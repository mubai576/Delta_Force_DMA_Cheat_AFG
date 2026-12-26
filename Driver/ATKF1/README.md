# ATK 驱动适配

本目录说明 AFG 如何通过 `D:\Project\driver\ATKF1` 提供的新版 ATK 驱动栈读取游戏内存。AFG 现在只支持 ATK 读取后端，交互页面提供本地命名管道、远程 QUIC 与 L2（Npcap）三种模式。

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

VMM 通过 ATK 适配器获得物理内存后，进程枚举、DTB/CR3、模块基址、scatter、键盘状态和符号等路径均复用 MemProcFS 层。旧 `SjzCoord` / `IntelLocal` / `DMA` 后端已移除。

## 运行前准备

1. 在目标机上构建并加载新版 ATK 驱动（参考 `D:\Project\driver\ATKF1\docs\OPERATIONS.md`）：
   - 普通物理内存后端：`ATK.sys` 作为服务 `ATK` 加载，设备 `\Device\ATK`，默认 VT 关闭；
   - L2 网络模式：安装 `ATK.net.sys`（单 `.sys` NDIS LWF，服务名 `ATK`，设备仍为 `\Device\ATK`）；或者使用 Npcap 作为 L2 发包后端，不依赖独立的 LWF 驱动。
2. 启动 `ATKd.exe`（默认监听命名管道 `\\.\pipe\ATK_Control_v1`；需要远程 QUIC 时可运行 `ATKd.exe --quic --quic-bind 0.0.0.0 --quic-port 8443`，首次连接需在 TUI 中批准或启动时加 `--quic-auto-approve`）。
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

# 无配置时显示 ATK 模式选择页面（1 本地 / 2 QUIC / 3 L2）
& $exe

# 命令行直接指定模式或设备串
& $exe --backend local
& $exe --backend quic
& $exe --backend l2
& $exe --backend atk --probe
& $exe --backend atk --atk-device "atk://quic=192.168.1.100:8443"
& $exe --backend atk --atk-device "atk://quic=192.168.1.100:8443,id=afg-client,name=AFG"
& $exe --backend atk --atk-device "atk://l2=auto,backend=npcap"
& $exe --backend atk --atk-device "atk://l2=02:00:00:00:00:01,if=0,backend=npcap"
```

交互规则：

- 驱动选择页面提供 3 个选项：`1` 本地模式、`2` QUIC 模式、`3` L2 模式。
- 若 `Backend.ini` 中已有保存的当前配置，启动时会先尝试直接连接；连接失败则显示驱动选择页面。
- 选择某个模式时，如果该模式已有保存配置则直接连接；没有配置时提示输入设备串/地址。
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
AtkDevice=atk://quic=192.168.1.100:8443
```

- `AtkMode=`：`local | quic | l2`，当前选中的模式；
- `AtkLocal=` / `AtkQuic=` / `AtkL2=`：各模式保存的设备串；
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

L2 设备串必须包含 `l2=` 参数；仅写 `atk://l2`（无 `=`）不会启用 L2。

## 只读会话

AFG 只读取内存，不调用任何 `ATKWrite*` / `ATKScatterWrite*` 接口。`ATKd.exe` 默认新会话只需读权限即可满足；`leechcore_device_atk.dll` 会依据会话权限设置 LeechCore 的 `fWritable`，VMM 仍可正常完成全部读取与 scatter。

## 排错

- `failed to load ATK.dll` / `leechcore_device_atk.dll` / `msquic.dll`：缺少 `x64\Release` 下的新版 ATK 运行库，或位数/目录不对；可运行 `Driver\ATKF1\Sync-AtkRuntime.ps1` 重新同步。
- `failed to load wpcap.dll`（或提示安装 Npcap）：L2 设备串使用了 `backend=npcap`，但系统未安装 Npcap 或 `wpcap.dll` 不在 `%SystemRoot%\System32\Npcap\` 与 DLL 搜索路径中。选择 L2 模式时 AFG 会自动下载并启动 Npcap 安装程序；若自动安装失败，请检查网络/管理员权限并手动安装 Npcap，或在本地放置 `npcap*.exe`（也可用 `AFG_NPCAP_INSTALLER` 指定路径）。
- `设备连接失败`：确认 `ATKd.exe` 正在运行且以管理员/`LocalSystem` 身份连接了 `\Device\ATK`；先用 `ATK-cli.exe query` 检查驱动是否 `READY`。旧 `atkf1d.exe` / `\Device\Atkf1` 驱动已不再匹配。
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
