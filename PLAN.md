# 项目调用梳理、缺陷修复与性能验证计划

## 工作基线

- 以当前工作树为准。开始时 main 分支的解决方案、主工程、配置、Function、Menu、RTModel、Radar、Read、struct.h 及 README 已有本地修改。Server、web、部分文档、工具和测试尚未跟踪。保留原有改动，按文件和差异块复核。
- 梳理两个工程及网页端的模块边界、主要调用方、数据归属和生命周期，范围覆盖受保护进程访问（提权、PID/模块基址解析、进程句柄与访问权限）、驱动桥接层（SjzCoord / IntelLocal / ATKF1 及 `Driver/` 目录）和自动控制模块（AimBot 目标筛选、预判、触发状态机及 KmBox 输入后端）。三类模块与通用组件一样纳入缺陷修复、性能优化和验收。
- 在本地使用合成输入和隔离的临时文件验证；驱动与受保护进程路径优先通过离线桩、生命周期测试或隔离测试机验证。性能指标只对应实际测量的路径；未执行的步骤标注 `NOT RUN` 并给出下一条复现命令。

## 分步执行

1. [x] **核对调用关系**。从工程文件、源代码入口与现有文档交叉核对，列出直接调用、共享状态和跨进程边界，标明关键源文件。
2. [x] **建立回归基线**。检查通用日志、配置与服务端资源处理，运行对应离线测试，记录可复现的缺陷和性能基线。
3. [x] **修复缺陷**。优先处理输入边界、数据损坏和资源生命周期问题，为已有测试遗漏的行为补回归并复测。
4. [x] **优化性能**。依据测量结果减少多余的处理或分配，使用相同环境和输入比较修改前后结果，同时检查输出一致性。
5. [x] **验收**。重跑受影响的测试，检查变更范围和空白错误，在本文档记录验证命令、结果与覆盖范围。
6. [ ] **受保护进程访问模块**。核对提权、PID/模块基址解析回退链、进程句柄生命周期与访问权限校验；补齐失败路径和边界测试，并在隔离测试机用合成目标进程做冒烟验证。
7. [ ] **驱动桥接层**。核对 IntelLocal 协议与生命周期、ATKF1 设备串/运行库/链式读取、SjzCoord 并发与 scatter 生命周期；补齐协议边界与错误注入测试，重跑 WDK 构建与离线回归。
8. [ ] **自动控制模块**。核对 `AimThread` 快照加锁、骨骼选择、预判与平滑计算、触发状态机、左键后端切换与释放、KmBox/SendInput 输入路径及线程回收；抽出纯函数补单元测试，并用模拟输入后端做离线验证。
9. [ ] **补充验收**。重跑全部离线测试与构建，记录新增测试、覆盖范围以及需要真实驱动、受保护进程或硬件设备的未验证项。

## 执行记录

### 第一步 · 调用梳理

[项目结构与调用图](docs/PROJECT_STRUCTURE.md) 已覆盖桌面程序、独立服务端、浏览器入口、配置生命周期、四条读取后端、驱动目录、自动控制线程以及头文件包含环。梳理依据为当前工作树的两个工程和源码，调用关系由静态阅读确认。受保护进程访问、驱动桥接层和自动控制模块从本计划的架构记录扩展为第六至第八步的检查与改进范围。

### 第二步 · 基线和优先级

- 原版 `RunLoggerTests.ps1`、`RunRadarRoomTests.ps1`、`RunRadarServerTests.ps1` 均通过。服务端测试仅使用回环地址与合成数据。
- 配置解析存在越界下标、无效数字异常和不完整数组覆盖。保存流程直接截断文件，页面未核对两个文件的写入结果。热键强制结束进程会跳过正常退出流程。
- 日志探针复现动态级别求值两次、模块名中的换行拆开记录。网页会将访问令牌放入轮询 URL。HTTP 头恰好到达容量边界时，读取循环在检查终止符前退出。
- 对本地 16 MiB 合成文件，旧版 HEAD 和 GET 的中位耗时分别为 43.945 ms 和 54.187 ms，服务端峰值工作集分别为 38.80 MiB 和 38.77 MiB。旧版 `Write` 写出 80 和 8192 字节的单行消息分别用时 4.898 和 13.237 微秒。

### 第三步 · 缺陷修复

| 范围 | 改动与验收依据 |
|---|---|
| [配置文件](Function/ConfigFile.h) | 逐行处理格式和范围异常，数组按目标长度完整解析后再写回。临时文件与目标同目录，关闭成功后替换。日志级别跟随主配置一起提交。两个 INI 各自独立提交，第二个失败时页面提示部分成功。 |
| [桌面入口相关工具](Function/Function.cpp) | 退出热键发出窗口退出消息。两处设备名读取共用带终止符空间的缓冲区，配置中的主机参数经校验后作为独立实参传递。使用 MSVC 对改动的桌面编译单元做语法检查。 |
| [日志](Function/Logger.h) | 动态级别仅求值一次。模块名中的 CR、LF 和正文内嵌换行均转义。原实现未通过新级别测试，修改后跨编译单元并发、二进制内容及单行验证通过。 |
| [服务端](Server/RadarServer.cpp) | 请求头包含终止符恰好 64 KiB 的边界测试在原版失败。改为每次追加后检查终止符并限制本次可读长度，保留同批到达的后续字节。 |
| [网页](web/js/ui.js) | 轮询通过 Bearer 请求头提交令牌，静态页响应使用 no-referrer。加载浏览器配置时忽略无效结构和非有限数，保留数值零。Node 使用模拟存储、DOM 和 fetch 验证。 |

### 第四步 · 同机性能对比

Windows x64，MSVC C++17，`/O2`。修改前后使用同一份本地测试程序和合成输入。表内为每次操作的中位耗时。

| 路径 | 修改前 | 修改后 | 服务端峰值工作集（前 → 后） |
|---|---:|---:|---:|
| HEAD，512 KiB | 1.676 ms | 0.359 ms | 6.79 → 5.84 MiB |
| GET，512 KiB | 2.103 ms | 0.605 ms | 7.29 → 5.84 MiB |
| HEAD，16 MiB | 43.945 ms | 0.351 ms | 38.80 → 5.82 MiB |
| GET，16 MiB | 54.187 ms | 13.990 ms | 38.77 → 5.82 MiB |
| 日志单行，80 字节 | 4.898 µs | 0.442 µs | — |
| 日志单行，8192 字节 | 13.237 µs | 0.686 µs | — |
| 日志含 CRLF，2050 字节 | 6.977 µs | 1.744 µs | — |

- HTTP 每组启动新进程，通过回环连接预热一次后取 9 次样本。计时包含连接和读取响应。GET 逐字节核对文件，HEAD 校验长度和空正文。静态文件从同一文件句柄获取长度，GET 以 64 KiB 缓冲区发送，HEAD 在发送响应头后返回。
- 日志调用 `app_log::Write`，输出到无缓冲的 Windows NUL。预热一轮后取 7 轮单条平均值的中位数，每轮 32,000 条，8192 字节场景每轮 10,000 条。单行消息批量追加，前缀与正文合并后在锁内一次写出并刷新。实际终端显示、网络外延和整机帧率均未计入。

### 第五步 · 验收

- 受影响的回归：`pwsh -NoProfile -File .\tests\RunConfigFileTests.ps1`、`RunRadarRoomTests.ps1`、`RunRadarServerTests.ps1`、`RunLoggerTests.ps1` 以及 `node .\tests\WebConfigTests.mjs`，全部通过。服务端集成测试继续使用回环地址、合成快照和临时静态目录。
- 全量离线回归：依次运行 `tests/Run*.ps1` 的 17 个脚本，全部通过。覆盖配置、日志、后端生命周期、协议、坐标解析、读取边界、绘制数据和 Radar 服务端。
- 构建验收：`C:\BuildTools\MSBuild\Current\Bin\MSBuild.exe .\AFG-Cheat-SJZ.sln -p:Configuration=Release -p:Platform=x64 -m -nologo -verbosity:minimal` 返回 0，生成 `x64\Release\AFG-Cheat-SJZ.exe` 和 `x64\Release\RadarServer.exe`。
- 质量检查：`git -c core.whitespace=cr-at-eol diff --check` 通过，另行排除 CRLF 后未发现新增的空格或制表符尾随。
- 构建仍报告第三方头文件宏重定义、浮点转换、符号比较和源文件代码页提示。补上 `WorldToScreen4D` / `WorldToScreen2D` 的兜底返回后，两个末尾路径返回值警告已消失。其余警告未影响构建结果。

### 第六步 · 受保护进程访问（待执行）

现状（静态阅读，`Observed`）：

- [main.cpp](main.cpp)：`ElevateToHigh()` 在读取后端选择前将当前令牌完整性提升到 High（`SECURITY_MANDATORY_HIGH_RID`）；`EnableDebugPrivilege()` 在后端连接成功后启用 `SeDebugPrivilege`。PID 与模块基址在轮询循环中等待，本地后端间隔 1 s，VMM 后端间隔 10 ms，VMM 路径在等待期间尝试 `FixCr3()`。
- [Memory/Backend.cpp](Memory/Backend.cpp)：PID 解析先尝试 `K32EnumProcesses` + `QueryFullProcessImageNameW`，再回退到窗口枚举；模块基址在 `CreateToolhelp32Snapshot` 被拒绝时回退到 `NtQueryInformationProcess` + PEB 遍历（`PEB->Ldr` 最多 2048 个节点，支持 `ImageBaseAddress` 兜底）。
- [Memory/IntelLocalClient.cpp](Memory/IntelLocalClient.cpp)：`OpenProcessForRead` 请求 `PROCESS_VM_READ | PROCESS_QUERY_LIMITED_INFORMATION`，每次请求校验 PID，读失败或短读时清零调用方缓冲区。
- [Memory/SjzCoordClient.cpp](Memory/SjzCoordClient.cpp)：以 `PROCESS_QUERY_LIMITED_INFORMATION` 打开目标进程并调整令牌特权。

工作项：

- [ ] 列出提权失败（非管理员、完整性级别设置失败、`SeDebugPrivilege` 启用失败）时启动流程的实际行为，决定是否在继续前显式告警或退出，并补对应测试。
- [ ] 核对 PID/模块基址解析回退链的误匹配风险：窗口枚举仅按 `UnrealWindow` 类名即可选中进程，存在多 Unreal 进程时可能误选；补充映像名优先匹配与多进程消歧。
- [ ] 核对进程句柄生命周期、PID 复用与进程创建时间校验在四条后端上的一致性，补充模拟句柄失效、进程退出和访问被拒绝的测试。
- [ ] 在隔离测试机使用合成目标进程验证 High 完整性 + `SeDebugPrivilege` 下的打开、读取与错误码映射；没有测试机时标注 `NOT RUN` 并给出复现命令。

验收标准：上述失败路径有可复现测试或明确的运行时日志，核对结论记录到本文档。

### 第七步 · 驱动桥接层（待执行）

现状（静态阅读与现有测试，`Observed`）：

- IntelLocal：[Driver/IntelLocal/intel_local_bridge.c](Driver/IntelLocal/intel_local_bridge.c) 与 [Memory/IntelLocalClient.cpp](Memory/IntelLocalClient.cpp) 共用 [Memory/IntelLocalProtocol.h](Memory/IntelLocalProtocol.h)（设备 `\\.\KtCtlBroker`，IOCTL `0x22E000`，请求结构 `0x10130` 字节）。驱动侧对 `READ` / `READ_BATCH` / `GET_MODULE_BASE` 执行 `IntelLocalBackendReadyStatus()` 就绪门控、用户地址范围校验和 PEB 遍历节点上限（2048）；设备 DACL 仅允许 SYSTEM/Administrators，并要求请求方与设备创建进程一致；`DriverUnload` 为 `NULL`，镜像未签名。
- IntelLocal 离线测试已覆盖生命周期 7 个场景与客户端 mock 协议；WDK 构建与镜像生成通过脚本执行，真实驱动加载与运行未在仓库自动测试。
- ATKF1：复用 VMM 层，经 `leechcore_device_atkf1.dll` + `atkf1.dll` + `atkf1d.exe` 接入 `\Device\Atkf1`；现有离线测试覆盖设备串校验、链式读取和线程状态探测，真实驱动加载与 QUIC 连接未自动测试。
- SjzCoord：`Client::Read` / `ReadForPid` / `ReadBatch` 使用共享锁并发访问设备，`LocalScatter` 句柄注册表使用 `std::shared_mutex`，`LocalScatterDestroy` 独占等待在途操作结束。

工作项：

- [ ] 对 IntelLocal 协议做边界与错误注入审查：请求长度、`length` 上限、模块名终止符、批量 `count` / `okCount` 一致性、短读清零、并发 `Open` / `Close` 与在途请求。
- [ ] 复核 `Driver/IntelLocal/intel_local_bridge.c` 与 `Memory/IntelLocalProtocol.h` 的 ABI 一致性（结构体大小、对齐、字段偏移），重跑 `Driver/IntelLocal/BuildIntelLocal.ps1` 确认镜像与日志生成。
- [ ] 为 ATKF1 设备串解析、运行库加载失败、链式读取错误与线程状态超时补回归；检查 `Atkf1Chain` 的串行化与退出清理。
- [ ] 在隔离 VM 中验证驱动加载、`--probe` 与只读会话；无法执行时记录 `NOT RUN` 与复现命令。

验收标准：离线协议与生命周期测试全部通过，WDK 构建返回 0，ABI 检查有明确结论。

### 第八步 · 自动控制模块（待执行）

现状（静态阅读，`Observed`）：

- [AimBot/AimBot.cpp](AimBot/AimBot.cpp)：`AimThread` 每轮在 `TargetLock` 下取目标快照、在 `CamLock` 下取相机与矩阵快照；包含目标切换延迟、锁定对象跟踪、预判/压枪、平滑与余数状态 `AimOutputState`。触发状态机按屏幕容差判定 `wantFire`；左键按下时记录当时后端，释放时沿用同一后端；`LeftButtonGuard` 在退出时释放左键。
- 输入后端：`MoveInternal` 支持 KmBox Net（`short` 夹紧）、KmBox BPro（延迟节流）与 `SendInput`；`SendLeftEvent` 对应三种后端。
- 预测与几何：`PredictPosition` 对弹速、预判强度和额外时间做有限性与范围夹紧，飞行时间上限 5 s；`AimBotAPI3WithState` 对平滑值、步长和余数做有限性检查与限幅。
- 退出：`g_exitRequested` 置位后 `AimThread` 退出，`main.cpp` 逐个 `join` 工作线程。

工作项：

- [ ] 为纯计算逻辑补单元测试：`PredictPosition`（非法与边界输入、最大迭代）、`SelectAimBone` / `SelectTriggerBone`（可见性、锁头、切换）、`GetMoveXY`、`WrappedAngleDelta`、`AimBotAPI3WithState` 的限幅与余数累计。
- [ ] 为输入层引入可注入的模拟后端，测试 `MoveInternal` / `SendLeftEvent` 失败路径、BPro 节流、后端中途切换时的左键释放。
- [ ] 复核 `AimThread` 对共享状态（`TargetLock`、`CamLock`、`PlayerLock`、`g_leftButton`）的访问与退出竞态；检查 `LeftButtonGuard` 与 `ReleaseLeft` 的失败重试。
- [ ] 用模拟输入与合成目标做离线闭环；真实 KmBox 与鼠标设备验证在隔离环境执行，未执行时标注 `NOT RUN`。

验收标准：新增单元测试通过；线程退出无残留按键；纯函数测试向量覆盖边界值。

### 第九步 · 补充验收（待执行）

- [ ] 运行全部 `tests/Run*.ps1` 与 `node tests/WebConfigTests.mjs`。
- [ ] 重新构建 `AFG-Cheat-SJZ.sln`（`Release|x64`），确认 `x64\Release\AFG-Cheat-SJZ.exe` 与 `x64\Release\RadarServer.exe` 生成。
- [ ] 汇总新增测试、覆盖范围与未验证项（真实驱动加载、受保护进程读取、KmBox/鼠标输入设备）。
