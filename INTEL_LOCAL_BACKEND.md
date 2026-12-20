# 本地读取后端（IntelLocal / SjzCoord）

仓库当前有三条读取后端，启动时在创建任何工作线程前选择一次：

| 后端 | 参数 | 设备 / 协议 |
|---|---|---|
| **SjzCoord（默认）** | `--backend sjz` | 本地驱动 `\\.\SJZCoordLab`（1203 协议 `CL_*`，`0x8338`）优先，回退旧 `\\.\SJZCoordMemory`（`COORD_*`，`0x8337`） |
| IntelLocal | `--backend local` | vt_hook 驱动（`\\.\KtCtlBroker`，[Memory/IntelLocalProtocol.h](Memory/IntelLocalProtocol.h)） |
| DMA | `--backend dma` | `leechcore.dll` + `vmm.dll`（MemProcFS，延迟加载） |

未传 `--backend` 时 [main.cpp](main.cpp) 显示交互菜单，**默认第 3 项 SjzCoord**；本地模式不加载 `vmm.dll` / `leechcore.dll`，DMA 模式才显式加载。

## IntelLocal：vt_hook 协议（当前实现）

[Memory/IntelLocalProtocol.h](Memory/IntelLocalProtocol.h) 与 [Memory/IntelLocalClient.cpp](Memory/IntelLocalClient.cpp) 对应当前 `\\.\KtCtlBroker` 协议：

- 设备：`\\.\KtCtlBroker`，IOCTL `VT_HOOK_IOCTL_REQUEST = 0x22E000`（`METHOD_BUFFERED`）；
- 请求：`VT_HOOK_DEVICE_REQUEST`（`0x10130` 字节：`version` / `operation` / `processId` / `address` / `length` / `result` / `operationStatus` / `bytesTransferred` / `moduleName[128]` / `data[65536]`）；
- 操作：`TEST_STATUS`（`result == VT_HOOK_STATUS_MARKER` 握手）、`QUERY_PLATFORM`、`READ`（单地址 ≤ 64 KiB）、`READ_BATCH`（`data` 头部 `u32 count; u32 okCount;` + `VT_HOOK_BATCH_ENTRY[]` + 负载，单次最多 1024 项）、`GET_MODULE_BASE`（UTF-16 模块名）；
- 无 `BIND` 步骤：每个请求携带 `processId`，客户端绑定只用进程句柄做存活/创建时间校验，并在每次读取时校验 `pid`；
- 批量路径不可用（`VT_HOOK_STATUS_NOT_SUPPORTED`）时自动回退为逐条 `READ`，并把能力状态记住直到重新 `Open()`；
- 读请求失败、短读、校验失败都会把调用方缓冲区清零，避免把部分数据当成成功结果。

[Driver/IntelLocal/intel_local_bridge.c](Driver/IntelLocal/intel_local_bridge.c) 已同步为同一 vt_hook 线协议：设备 `\\.\KtCtlBroker`、`0x22E000`、`TEST_STATUS` / `QUERY_PLATFORM` / `READ` / `READ_BATCH` / `GET_MODULE_BASE`（PEB `InMemoryOrderModuleList` 遍历）。`Driver/IntelLocal/intel_local_backend.*` 保留 VMX 后端生命周期状态机，其状态块只用于驱动侧诊断/自测，不再出现在读协议里。驱动对 `READ` / `READ_BATCH` / `GET_MODULE_BASE` 重新执行 `IntelLocalBackendReadyStatus()` 就绪门控；PEB/LDR 遍历只通过 `MmCopyMemory` 读取用户态内存、校验用户地址范围并限制最多 2048 个模块节点，避免内核直接解引用用户指针与链表环。设备 DACL 仅允许 SYSTEM/Administrators，`IntelLocalDeviceControl` 还要求请求方与设备创建进程一致；驱动本身不保存每 PID 的 `PROCESS_VM_READ` 句柄，目标进程句柄存活/创建时间校验在客户端完成（`OpenProcessForRead` 仍要求 `PROCESS_VM_READ | PROCESS_QUERY_LIMITED_INFORMATION`）。驱动源码尚未在 WDK 环境重新构建/加载验证。

旧 `\\.\IntelLocalReader` 协议（`BIND` / `QUERY` / `QUERY_BACKEND` / `READ_BATCH` 批头）已移除，客户端测试已重写为 vt_hook 协议 mock 测试。

## SjzCoord（默认本地后端）

[Memory/SjzCoordClient.h](Memory/SjzCoordClient.h) / [Memory/SjzCoordClient.cpp](Memory/SjzCoordClient.cpp)：

- `Client::Read` / `ReadForPid` / `ReadBatch` 使用共享锁并发访问设备，仅 `Open` / `Close` / `BindProcess` 持独占锁；scatter 输入/输出缓冲改为 `thread_local`，多线程可并发发起 IOCTL；
- 1203 `CL_IOCTL_READ_SCATTER` 支持一次提交最多 `CL_MAX_SCATTER_ENTRIES` 个区间；`LocalScatter` 句柄注册表在 [Memory/Backend.cpp](Memory/Backend.cpp) 使用 `std::shared_mutex`，不同句柄的 prepare/execute/read 可并行；`LocalScatterDestroy` 取独占锁等待在途操作结束，`LocalScatterExecute` 在整个 IO 期间持有共享锁，避免执行中句柄被释放（UAF）。

## 线程模型与锁

- 工作线程：`GetData`（世界枚举）、`ScatterData`（角色/骨骼）、`ScatterCamera`（相机）、`ScatterBoxData`（容器/盒子）、`UpMode`、`AimThread`、`雷达线程`、`CR3线程`；`main.cpp` 退出时置 `g_exitRequested` 并逐个 `join()`。
- `CamLock`（`shared_mutex`）保护 `GData::ACamera` / `GData::AMatrix`；`GameLock` 保护 `GData::Game`；`PlayerLock` 保护 `GData::LPlayere` / `LastWeapon*` / `LastBulletSpeed`；`MapLock` 保护地图几何字段；`Map::MapObj` / `MiniMapObj` / `DrawMap` 为原子变量。
- `开关.当前地图` 使用 `SafeString`（内部 `shared_mutex`），避免采集线程改写 `std::string` 时绘制/菜单线程读到已释放缓冲。

## 测试

```powershell
powershell -File .\tests\RunIntelLocalClientTests.ps1 -Compiler clang++
```

[IntelLocalClientTests.cpp](tests/IntelLocalClientTests.cpp) 通过 `MockTransport` 覆盖：握手/失败分支、绑定与 PID 复用、单读、>64 KiB 拆分、批量打包、部分失败隔离、batch 不支持回退、短读/失败清零、1024 项批量上限、`GET_MODULE_BASE`、未绑定读取拒绝；已用 MSVC `/W4 /WX` 编译运行通过。`IntelLocalBackendTests.c` 的 active / init-failure / inactive / zero-cpus / thread-failure / vendor / irql 七个场景也已通过。DMA、真实本地驱动与 WDK 驱动编译仍依赖对应环境，未在本仓库自动测试（NOT RUN）。
