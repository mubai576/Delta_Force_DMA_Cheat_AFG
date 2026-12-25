# IntelLocal vt_hook 桥接驱动

本目录构建一个带独立名称的未签名 `intel-local-backend.sys`，基于参考的 Intel 驱动源树，不改动原始 `Intel_sys` 源码与镜像。桥接层遵循共享的 [Memory/IntelLocalProtocol.h](../../Memory/IntelLocalProtocol.h) ABI，设备名与协议与用户态客户端一致。

## 协议

- 设备：`\\.\KtCtlBroker`，IOCTL `VT_HOOK_IOCTL_REQUEST = 0x22E000`（`METHOD_BUFFERED`，`FILE_READ_DATA`）。
- 请求结构：`VT_HOOK_DEVICE_REQUEST`（`0x10130` 字节，见 `Memory/IntelLocalProtocol.h`）。
- 支持操作：
  - `TEST_STATUS`：校验状态标记，用于握手；
  - `QUERY_PLATFORM`：查询平台信息；
  - `READ`：按 `processId` 读取单个地址区间（≤ 64 KiB）；
  - `READ_BATCH`：批量读取，`data` 头部为 `u32 count; u32 okCount;`，后接 `VT_HOOK_BATCH_ENTRY[]` 与负载，单次最多 1024 项；
  - `GET_MODULE_BASE`：按 UTF-16 模块名返回模块基址。
- 无 `BIND` 操作：每个请求携带 `processId`，客户端负责进程句柄存活/创建时间校验；驱动侧重新执行 `IntelLocalBackendReadyStatus()` 就绪门控。
- `READ` / `READ_BATCH` / `GET_MODULE_BASE` 会校验用户地址范围并限制模块遍历节点数（最多 2048），PEB/LDR 遍历只通过 `MmCopyMemory` 读取用户态内存，避免直接解引用用户指针与链表环。
- 设备 DACL 仅允许 SYSTEM/Administrators，`IntelLocalDeviceControl` 要求请求方与设备创建进程一致。
- 读失败、短读或校验失败时不返回部分成功结果；用户态客户端会将调用方缓冲区清零。
- 批量路径不可用时返回 `VT_HOOK_STATUS_NOT_SUPPORTED`，客户端自动回退为逐条 `READ`。

`intel_local_backend.*` 保留 VMX 后端生命周期状态机，其状态块只用于驱动侧诊断/自测，不出现在读协议中。驱动生命周期按“先完成设备与分发初始化，最后创建一个内核工作线程并调用 `TbsHvInit()`”执行；`DriverUnload` 保持 `NULL`，启动后 `DriverEntry` 返回成功，详细状态可通过查询接口获取。

## 构建

从仓库根目录执行（PowerShell 执行策略受限时可加进程级 `-ExecutionPolicy Bypass`）：

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Driver\IntelLocal\BuildIntelLocal.ps1
```

默认使用 Visual Studio 2022 Build Tools、WDK `10.0.26100.0` 与同级的 `Intel_sys` 参考源码目录。可用 `-ReferenceSource`、`-VisualStudioRoot`、`-WdkRoot`、`-WdkVersion` 选择等效输入。工程/暂存路径需为 ASCII；所有生成输入、对象、日志与输出都位于本目录 `build` 下。重复构建会覆盖自身暂存副本，不删除其他目录。

输出：

- `build/intel-local-backend.sys`：未签名 x64 驱动镜像；
- `build/build.log`：参考编译器/链接器/PE 校验输出；
- `build/reference`：复制的源码与生成的构建批处理。

脚本不执行签名、证书更改、服务安装或驱动加载。运行时行为仍需在部署驱动后验证，本构建只生成镜像。

## 测试

离线生命周期测试（不执行 VMX，也不加载驱动）：

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tests\RunIntelLocalBackendTests.ps1
```

七个场景覆盖延迟执行/激活状态、初始化失败、非激活结果、CPU 数为零、线程创建失败、非 Intel 厂商与错误 IRQL。客户端测试（`tests/RunIntelLocalClientTests.ps1`）覆盖状态轮询、握手、单读/批量读、回退与协议校验。WDK 编译、链接与 x64 PE 校验用于验证驱动头文件与构建输入；主机桩只验证适配器的生命周期。
