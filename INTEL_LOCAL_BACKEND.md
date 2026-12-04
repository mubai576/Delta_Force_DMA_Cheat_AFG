# Intel 本地读取后端

本次增加了独立的 `IntelLocal` 读取后端。程序启动时可选择 DMA 或本地驱动；命令行参数优先，未指定时显示交互菜单：

```text
AFG-Cheat-SJZ.exe --backend dma
AFG-Cheat-SJZ.exe --backend local
AFG-Cheat-SJZ.exe --backend local --probe
```

默认选项仍是 DMA。选择只在工作线程启动前生效，两个后端不会共享 VMM handle、scatter handle 或 CR3 状态。DMA 的初始化、动态 CR3、MemProcFS 缓存刷新和旧版路径保留；`vmm.dll` 与 `leechcore.dll` 配置为延迟加载，因此本地模式启动不依赖 DMA DLL。

## 本地协议

[Memory/IntelLocalProtocol.h](Memory/IntelLocalProtocol.h) 定义了四个请求：

- `QUERY`：核对版本、能力、请求数和输出上限；
- `QUERY_BACKEND`：查询后端的启动状态、NTSTATUS、类型和已就绪 CPU 数；
- `BIND`：驱动验证应用自己持有的 `PROCESS_VM_READ` 进程句柄；
- `READ_BATCH`：对用户虚拟地址执行完整读取。

`QUERY_BACKEND` 是由 `INTEL_LOCAL_CAP_BACKEND_STATUS` 声明的协议 v1 扩展。新客户端继续兼容仅声明 `READ_BATCH` 的旧驱动；新驱动与本次重建的客户端配套使用，旧客户端会把新增能力视为未知能力。状态查询只提供观测，不开放启动、停止或 VMX 控制命令。

驱动来自 [Driver/IntelLocal](Driver/IntelLocal)。它使用 `Intel_sys` 的派生源码构建出单独的 `intel-local-backend.sys`，没有改写参考目录或原有 DMA 文件。桥接只开放上述读取协议，不开放物理内存、页表、hook 或 VMX 控制命令。每个文件句柄绑定自己的目标进程；进程退出同步、地址范围检查、短读归零和每项状态均在驱动侧执行。

构建本地驱动：

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass `
  -File .\Driver\IntelLocal\BuildIntelLocal.ps1
```

脚本只生成未签名镜像，并把阶段文件放在 `Driver/IntelLocal/build`。它不会安装服务、签名或加载驱动。当前仓库只做了 WDK 编译、链接和 x64 PE 检查，没有在这台机器加载它。

部署条件：

- Windows 10/11 x64；编译环境为 MSVC v143、WDK 10.0.26100.0，应用使用对应的 Visual C++ 运行库。
- 目标机器须按其现有驱动签名策略接受部署镜像；当前生成的未签名产物尚未完成这一步。
- 设备 `\\.\IntelLocalReader` 只允许 SYSTEM/Administrators 访问，应用应使用具有该设备访问权限的进程令牌启动。
- 应用必须成功获得目标进程的 `PROCESS_VM_READ | PROCESS_QUERY_LIMITED_INFORMATION` 句柄；驱动会再次验证读取权限。`--probe` 验证设备、协议与后端就绪状态，成功后仍需实际绑定目标进程。
- 派生驱动通过 `tbshv.h` 的 C ABI 在线程中执行 `TbsHvInit()`，因此仍受原核心的 Intel CPU、VMX 可用性及 hypervisor 共存条件约束。设备创建与派遣表初始化先于线程启动；`DriverEntry` 创建线程后立即返回，应用通过状态查询确认就绪。完整 VMX 运行行为尚未实测。
- 本地客户端每 100ms 查询一次启动状态，最多等待 10 秒；只有 `ACTIVE`、成功状态与有效 CPU 数一致时才建立会话。`FAILED` 返回 Win32 `ERROR_GEN_FAILURE`，超时返回 `ERROR_TIMEOUT`，通信错误保留原 Win32 错误；退出时关闭设备。驱动在就绪前阻止绑定和读取。工作线程启动后即保留驱动镜像，初始化失败也会保留设备以供查询状态；服务启动成功不等于后端已经就绪。
- 原核心保留 `DriverUnload=NULL`，成功加载后更换驱动版本须重启机器。应用的“重连”只重建设备文件句柄和目标绑定，不执行驱动卸载或重载。

构建应用选择器：

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass `
  -File .\tools\BuildDualBackend.ps1

# 生成本地模式探测目录，不复制 DMA DLL
powershell.exe -NoProfile -ExecutionPolicy Bypass `
  -File .\tools\BuildDualBackend.ps1 -WithoutDmaRuntime
```

默认输出为 `x64/DualBackendRelease`，包含公共运行库与 DMA DLL；带 `-WithoutDmaRuntime` 时输出为独立的 `x64/LocalBackendRelease`，仍复制全部公共运行库。两者使用同一套后端选择代码，均保留原 `x64/Release`。若本地专用目录已手动放入 DMA DLL，脚本会报出路径并退出，不删除现有文件。

验证本地模式不加载 DMA DLL：

```powershell
.\x64\LocalBackendRelease\AFG-Cheat-SJZ.exe --help
.\x64\LocalBackendRelease\AFG-Cheat-SJZ.exe --backend local --probe
```

没有安装设备时，第二条命令会报告设备打开失败并退出；它不会回退到 DMA，也不会进入读取线程。设备出现通信错误时，本地会话被清理，重连按钮会重新打开设备并绑定新的目标进程。DMA 模式下重连仍使用原有 VMM 刷新和模块获取流程。

## 离线验证

- `IntelLocalBackend`：7 组测试通过，以 host stub 验证延迟执行、一次性启动、就绪状态、初始化失败、非活动结果、CPU 数为零、线程创建失败、CPU 厂商与 IRQL 条件；测试不执行 VMX。
- `IntelLocalClient`：11 组测试通过，覆盖协议拒绝、启动状态握手、有界轮询与最终查询、超时、旧协议兼容、句柄生命周期、PID 重用、分包、Multi-MiB 组装、短读归零、部分成功保留、畸形响应、退出状态、边界和并发 rebind。
- `LocalScatter`：4 组测试通过，覆盖准备范围、偏移读取、重叠范围、短读丢弃、session 变化和边界。
- 原有 NamePool 14 组、ExactReader、坐标 8 组测试继续通过。
- Release x64 双后端和干净本地专用目录构建通过；已有编译警告为工程原有 `/sdl` 与 `/GS-`、窄化转换等警告。
- 两个输出目录的 11 个公共 DLL 与原依赖逐一比对 SHA256 一致；DMA DLL 仅放入双后端输出目录。
- 两个目录的 `--help` 均成功；两者的 `--backend local --probe` 均按预期以 Win32 error=2、进程退出码 1 报告未安装设备。
- 原 DMA 可执行文件 SHA256 保持为 `8DB03F69E4744B17797608E8E3AF7946EB1AB84EF1B02A0E9A3B1EDF537FD2A0`。
- 未进行真实 DMA 设备或本地驱动加载测试；本地驱动产物是未签名镜像。
