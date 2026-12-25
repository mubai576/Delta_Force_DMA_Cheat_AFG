# ATKF1 驱动适配

本目录说明 AFG 如何通过 `D:\Project\driver\ATKF1` 提供的驱动栈读取游戏内存。

## 架构

ATKF1 内核驱动只暴露物理内存读写（以及 Hook / 测试页 / 生命周期），不直接提供进程虚拟地址读取和模块枚举。因此适配复用已有的 MemProcFS/VMM 层：

```text
x64\Release\*.exe --backend atkf1
  -> vmm.dll / leechcore.dll
  -> leechcore_device_atkf1.dll   (ATKF1 的 LeechCore 设备适配器)
  -> atkf1.dll                    (ATKF1 用户态 C API)
  -> atkf1d.exe                   (本地代理：命名管道或 QUIC)
  -> \Device\Atkf1                (ATKF1.sys 驱动)
```

VMM 通过 ATKF1 适配器获得物理内存后，进程枚举、DTB/CR3、模块基址、scatter、键盘状态和符号等路径与 `--backend dma` 保持一致。`--backend atkf1` 属于 VMM 后端（`mem::IsLocal()` 为 false），不会走 `IntelLocal`/`SjzCoord` 的本地直读路径。

## 运行前准备

1. 在目标机上构建并加载 ATKF1 驱动（参考 `D:\Project\driver\ATKF1\docs\OPERATIONS.md`）：
   - 标准入口：`ATKF1.sys` 作为服务 `ATKF1` 加载；
   - 手动映射入口：外部加载器映射 `ATKF1.manual.sys` 并进入 `READY`。
2. 启动 `atkf1d.exe`（默认监听命名管道 `\\.\pipe\ATKF1_Control_v1`；需要远程时加 `--quic --quic-bind 0.0.0.0 --quic-port 8443`）。
3. 将以下 ATKF1 运行库复制到可执行文件同目录（`x64\Release`）：
   - `atkf1.dll`
   - `leechcore_device_atkf1.dll`
   - `msquic.dll`（仅 QUIC 模式需要）

   可执行同步脚本：

   ```powershell
   powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Driver\ATKF1\Sync-Atkf1Runtime.ps1
   ```

4. 保持 `vmm.dll` / `leechcore.dll` 与可执行文件同目录（打包目录中已有，版本为 LeechCore 2.23.5 / VMM 5.19.5）。

## 启动方式

```powershell
$exe = (Get-ChildItem -File .\x64\Release\*.exe |
        Where-Object { $_.Name -notmatch 'Test' } |
        Select-Object -First 1).FullName

# 本地命名管道（默认设备 spec 为 "atkf1"）
& $exe --backend atkf1

# 仅探测 ATKF1 设备与 VMM 初始化
& $exe --backend atkf1 --probe

# QUIC 远程 ATKF1（首次连接需在 atkf1d TUI 中批准，或使用 --quic-auto-approve）
& $exe --backend atkf1 --atkf1-device "atkf1://quic=192.168.1.100:8443"
& $exe --backend atkf1 --atkf1-device "atkf1://quic=192.168.1.100:8443,id=afg-client,name=AFG"
& $exe --backend atkf1 --atkf1-device "atkf1://quic=192.168.1.100:8443,target=fpga"
```

不带参数启动时，交互菜单提供第 4 项“本地 ATKF1 驱动（LeechCore/VMM）”。

### 使用 Backend.ini 配置（无需命令行参数）

项目根目录和 `x64\Release` 提供 `Backend.ini` 模板。取消 `Backend` 行注释后启动会跳过交互菜单、直接使用配置的后端；命令行 `--backend` / `--atkf1-device` 始终优先于 `Backend.ini`。

远程 QUIC 示例：

```ini
# Backend: sjz | local | dma | atkf1
Backend=atkf1

# 远程 atkf1d.exe 地址，HOST 换成运行驱动的机器的局域网 IP
Atkf1Device=atkf1://quic=192.168.1.100:8443

# 可选：显示名、持久 ClientId、证书指纹固定、超时
# Atkf1Device=atkf1://quic=192.168.1.100:8443,name=AFG,id=afg-client,thumbprint=<40位SHA1>,timeout=15000,approve_timeout=120000
```

本地命名管道模式：

```ini
Backend=atkf1
Atkf1Device=atkf1
```

只配置 `Atkf1Device` 而不配置 `Backend` 时仍会显示启动菜单，选择第 4 项后使用该设备串。默认模板中 `Backend` 保持注释状态，不改变原有默认 `sjz` 菜单行为。

`--atkf1-device` 只接受以 `atkf1` 开头的 LeechCore 设备字符串（`atkf1`、`atkf1:...`、`atkf1://...`），长度必须小于 260 字节。常用参数：

| 参数 | 说明 |
|---|---|
| `quic=<host:port>` | 连接远端 `atkf1d.exe` 的 QUIC 端口 |
| `target=<目标>` | 远端转发目标；省略或 `atkf1` 表示直连 ATKF1 驱动，也可转发到 `fpga` 或转储文件 |
| `id=<ClientId>` / `name=<名称>` | QUIC 客户端身份 / 显示名 |
| `thumbprint=<40位SHA1>` | 校验服务端证书指纹 |
| `timeout=<ms>` / `approve_timeout=<ms>` | 连接超时 / 审批等待超时 |

## 只读会话

AFG 只读取内存，不调用 `Atkf1Write*`。`atkf1d.exe` 默认新会话只有读权限即可满足；`leechcore_device_atkf1.dll` 会依据会话权限设置 LeechCore 的 `fWritable`，VMM 仍可正常完成全部读取与 scatter。

## 排错

- `failed to load atkf1.dll` / `leechcore_device_atkf1.dll` / `msquic.dll`：缺少 `x64\Release` 下的 ATKF1 运行库，或位数/目录不对。
- `设备连接失败`：确认 `atkf1d.exe` 正在运行且以管理员/`LocalSystem` 身份连接了 `\Device\Atkf1`；先用 `atkf1-cli query` 检查驱动是否 `READY`。
- QUIC 模式连接超时：首次连接需在 `atkf1d` 界面批准（或使用 `--quic-auto-approve`）；检查防火墙 UDP 端口和 `thumbprint`。
- 不要用 ATKF1 发行包里的旧 `leechcore.dll` 覆盖本项目的 `leechcore.dll`；两者同为 2.23.5 系列，本项目目录中的版本已与 `VMM.dll` 匹配。

## 离线测试

```powershell
pwsh -NoProfile -File .\tests\RunAtkf1BackendTests.ps1
pwsh -NoProfile -File .\tests\RunAtkf1ChainTests.ps1
pwsh -NoProfile -File .\tests\RunAtkf1ThreadXStateTests.ps1
```
