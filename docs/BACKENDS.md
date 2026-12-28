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

已移除的旧后端：`SjzCoord`（`--backend sjz`）、`IntelLocal`（`--backend local` 旧 vt_hook 驱动）、`DMA`（FPGA）。`Backend.ini` 中出现这些旧 `Backend=` 值会直接报错提示。

ATK 在交互菜单中提供三种连接模式：

| 模式 | 菜单 | 设备串 | 说明 |
|---|---|---|---|
| 本地模式 | `1` | `atk` | 默认命名管道 `\\.\pipe\ATK_Control_v1`，需先启动 `ATKd.exe` |
| QUIC 模式 | `2` | `atk://quic=HOST:PORT[,...]` | 远程 `ATKd.exe`，MsQuic / TLS 1.3 / UDP，需要 `msquic.dll` |
| L2 模式 | `3` | `atk://l2=<auto\|MAC>,backend=npcap[,...]` | 以太网通道，默认通过 Npcap `wpcap.dll` 发包；选择 L2 时自动检查并按需下载安装 Npcap |

也可以使用命令行非交互指定：

```powershell
$exe = (Get-ChildItem -File .\x64\Release\*.exe | Where-Object { $_.Name -notmatch 'Test' } | Select-Object -First 1).FullName
& $exe --backend local
& $exe --backend quic
& $exe --backend l2
& $exe --backend atk --atk-device "atk://quic=192.168.1.100:8443"
& $exe --backend atk --atk-device "atk://l2=auto,backend=npcap"
& $exe --backend atk --probe
```

## 启动流程与配置保存

1. 命令行参数 `--backend` / `--atk-device` 优先于 `Backend.ini`。
2. 没有命令行覆盖时，从当前工作目录读取 `Backend.ini`（不存在则尝试可执行文件同目录）。
3. 如果配置中存在已保存的模式与设备串（`AtkMode=` + 对应模式设备串，或兼容键 `AtkDevice=`），启动时直接连接；连接失败则进入驱动选择页面。
4. 驱动选择页面提供 3 个 ATK 模式。若该模式已有保存配置则直接连接；没有配置时提示输入，用户输入后连接。
5. 连接成功后自动把所选模式、设备串及兼容键写入 `Backend.ini`（`AtkMode=`、`AtkLocal=`、`AtkQuic=`、`AtkL2=`、`AtkDevice=`）。连接失败则记录错误并返回驱动选择页面。
6. `--probe` 只做设备连接探测后退出。

`Backend.ini` 示例：

```ini
Backend=atk
AtkMode=quic
AtkLocal=atk
AtkQuic=atk://quic=192.168.1.100:8443
AtkL2=atk://l2=auto,backend=npcap
AtkDevice=atk://quic=192.168.1.100:8443
```

兼容旧键：`Backend=atkf1`、`Atkf1Device=`、`--backend atkf1`、`--atkf1-device`。旧 `Backend=sjz|local|dma` 不再接受。

## 线程模型与锁

- 工作线程：`GetData`（世界枚举）、`ScatterData`（角色/骨骼）、`ScatterCamera`（相机）、`ScatterBoxData`（容器/盒子）、`UpMode`、`AimThread`、地图线程、`CR3` 线程及 RTModel 射线线程；`main.cpp` 退出时置 `g_exitRequested` 并逐个 `join()`。
- `CamLock`（`shared_mutex`）保护 `GData::ACamera` / `GData::AMatrix`；`GameLock` 保护 `GData::Game`；`PlayerLock` 保护 `GData::LPlayere` / `LastWeapon*` / `LastBulletSpeed`；`MapLock` 保护地图几何字段；`Map::MapObj` / `MiniMapObj` / `DrawMap` 为原子变量。
- `开关.当前地图` 使用 `SafeString`（内部 `shared_mutex`），避免采集线程改写 `std::string` 时绘制/菜单线程读到已释放缓冲。

## 测试

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\RunAtkBackendTests.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\RunBackendConfigTests.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\RunAtkChainTests.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\RunAtkThreadXStateTests.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\RunPositionReaderTests.ps1
```

完整运行库准备、设备串参数与排错见 [Driver/ATKF1/README.md](../Driver/ATKF1/README.md)。
