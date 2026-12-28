# 重构基线记录

> 记录日期：2026-12-28
>
> Git 基线：`0dbd354`
>
> 执行计划：[REFACTOR_PLAN.md](REFACTOR_PLAN.md)

本文记录重构开始前可以复现的离线基线。ATK 设备、游戏进程和长时间运行性能必须在具备对应环境的主机上继续记录，不能由离线结果代替。

## 1. 工具链与构建

- Visual Studio Build Tools：MSBuild `17.14.60+43b635718`
- 工具集：`v143`
- 配置：`Release|x64`
- 构建命令：

```powershell
& 'C:\BuildTools\MSBuild\Current\Bin\MSBuild.exe' `
  .\AFG-Cheat-SJZ.sln -p:Configuration=Release -p:Platform=x64 -m -v:minimal
```

- 构建结果：`AFG-Cheat-SJZ.vcxproj` 和 `RadarServer.vcxproj` 均成功，生成 `x64\Release\AFG-Cheat-SJZ.exe` 与 `x64\Release\RadarServer.exe`。

## 2. 离线测试结果

`RunDataPlaneTests.ps1` 和 `RunArchitectureChecks.ps1` 是重构新增护栏，不计入原始测试基线。

| 测试 | 结果 | 说明 |
|---|---|---|
| `node tests/WebConfigTests.mjs` | 通过 | 网页配置、时区、令牌迁移和匿名请求 |
| `RunAtkBackendTests.ps1` | 通过 | ATK 模式与设备串 |
| `RunAtkChainTests.ps1` | 通过 | ATK 链式读取 |
| `RunAtkThreadXStateTests.ps1` | 通过 | 线程上下文协议 |
| `RunBackendConfigTests.ps1` | 通过 | 后端配置解析和保存 |
| `RunConfigFileTests.ps1` | 通过 | 配置文件解析、替换和失败处理 |
| `RunPositionReaderTests.ps1` | 通过 | 11 组位置解码测试 |
| `RunDeadBodyTypeTests.ps1` | 通过 | 尸体类型与读取失败语义 |
| `RunExactReaderTests.ps1` | 通过 | 非连续页读取与完整读取状态 |
| `RunLoggerTests.ps1` | 通过 | 日志级别、过滤、并发与持久化 |
| `RunNamePoolTests.ps1` | 通过 | 名称池缓存、读取与并发清理 |
| `RunPlayerArmorDisplayTests.ps1` | 通过 | 护甲显示与布局 |
| `RunRadarRoomTests.ps1` | 通过 | 房间号归一化和隔离规则 |
| `RunPlayerArmorImGuiTests.ps1` | 前置条件未满足 | 脚本默认要求先用 `IntDir=_scratch\armor-display-confirm\obj` 生成 ImGui 对象；本次普通构建没有产生该目录，不是已观察到的运行回归 |
| `RunRadarServerTests.ps1` | 既有失败 | `GET /api/health` 携带 `Host: localhost:` 期望返回 403，当前返回 200（`tests/RadarServerIntegrationTest.py:209`） |

雷达服务端失败在重构开始前已存在，应独立跟踪和修复，不计为重构引入的回归，但在网络/服务端相关阶段不能扩大受影响测试范围而不说明。

## 3. 尚待在目标设备补录的基线

- ATK 本地、QUIC、L2 三种模式的连接、`--probe` 和断开恢复。
- 游戏进入、地图加载、世界切换、目标进程变化与 CR3 修补。
- 坐标捕获安装、命中、未命中、过期、本地回退和捕获卸载。
- 至少一次长时间运行后的线程稳定性、内存增长和正常/异常退出。
- 同机性能数据：`GetData`/`ScatterData`/相机实际频率、IOCTL/周期、SIO 分段、坐标命中/回退、帧时间、CPU 与雷达发送频率。

## 4. 性能采集入口

- `Read/Read.cpp` 的 `GETDATA-IO` 与 `SIO` 调试日志提供周期和每周期 IOCTL 信息。
- `Read/CoordinateCollectFps()` 提供包含解密开销的坐标采集频率。
- `Read/PositionCapture.cpp` 的统计输出提供请求、命中、未命中、过期、回退、捕获事件和分类计数。
- `GetStats()` 提供进程内坐标捕获累计值。
- 外部对比需要同时固定关闭其他高占用程序，并记录游戏构建、ATK 连接模式和采样时长。

## 5. 全局共享状态消费者清单

重构开始时静态检索到旧 `GData`、锁名和相关读写约 199 处源码引用。该数字只用于追踪旧总线是否下降，不是接口计数。

| 状态 | 当前生产者 | 当前消费者/用途 |
|---|---|---|
| `DataA` | `GetData` 发布角色候选和死亡通知 | `ScatterData` 复制并物化角色 |
| `DataB` | `GetData` 发布容器和死亡盒候选 | `ScatterBoxData` 复制并读取内容 |
| `DataAA` | 当前无有效读写 | 后续清理候选 |
| `DrawA` | `GetData` 发布物品、调试物品、锁和撤离点 | `Draw`、雷达线程 |
| `DrawB` | `ScatterData` 发布角色和战术死亡快照 | `Draw`、雷达线程、RTModel |
| `DrawC` | `ScatterBoxData` 发布 Box 和死亡盒快照 | `Draw`、雷达线程 |
| `CamLock` | `ScatterCamera` 发布相机与矩阵 | `Draw`、`AimThread`、RTModel、`ScatterBoxData` 等 |
| `GameLock` | 世界/游戏状态采集发布 `GData::Game` | 世界与地图相关读取 |
| `PlayerLock` | `ScatterData` 发布本人、武器、弹药和后坐力状态 | `AimThread`、`Draw`、`Menu`、`ScatterBoxData` 等 |
| `MapLock` | 地图采集更新几何和缩放状态 | `Draw`、RTModel 等 |
| `TargetLock` | `Draw` 写目标玩家和扳机目标玩家 | `AimThread` 和 Draw 自身查询/清理 |
| `Radar::radar_mutex` | 菜单和雷达连接逻辑 | Radar 线程连接、配置和发送 |

目标进程/Target 地址、CR3、`mem::Baseaddr`、世界指针、坐标会话密钥和缓存还存在各自的全局状态或模块级静态状态。这些状态将在对应数据流迁移时收敛到 `MemorySession`、`WorldEpoch` 和坐标服务，不在 R0 中直接改动。
