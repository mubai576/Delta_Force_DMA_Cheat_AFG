# 统一日志系统

所有项目运行期日志统一使用 `Function/Logger.h`，不依赖第三方日志库。桌面端和独立 `RadarServer` 共用同一格式、级别阈值和 UTF-8 编码约定。

## 设置页与启动参数

进入 **设置 → 日志输出 → 日志输出级别**，可选择 TRACE / DEBUG / INFO / WARN / ERROR / FATAL / OFF，切换立即生效，无需重启；卡片同时显示当前生效级别。

- 点击“保存全部配置”后，`SaveConfig` 通过 `WriteConfigLevel` 将当前级别写入同一个临时文件。文件关闭成功后再替换 `Config.ini`，不改变其他配置项。
- 启动时优先使用显式 `--log-level`，否则读取 `Config.ini`；旧配置没有此项、文件缺失或级别无效时使用 INFO。
- 启动后的配置自动加载不会覆盖显式命令行级别；在设置页选择新级别或点击“重新加载配置”可主动修改当前级别。
- “重新加载配置”恢复保存的级别；旧配置没有此项或值无效时保持当前级别。
- `OFF` 只关闭统一日志，不隐藏 `--help`、交互式驱动选择提示等用户界面文本。

```powershell
$exe = ".\x64\Release\AFG-Cheat-SJZ.exe"

# 只看重要状态和异常
& $exe --log-level info

# 查看周期统计与性能诊断
& $exe --log-level debug

# 查看逐对象、逐点详细诊断；输出量较大，建议仅短时使用
& $exe --log-level trace

# 只看警告及以上
& $exe --log-level warn
```

参数可与原有启动参数组合；级别名不区分大小写，`warning` 等价于 `warn`。缺失或无效的级别会输出中文错误并返回退出码 `2`，不会连接设备。

## 级别约定

| 级别 | 使用场景 | 输出示例 |
|---|---|---|
| TRACE | 逐对象、逐点、地址链和线程明细，排查时短时开启 | 地图对象、绘制明细、瞄准点 |
| DEBUG | 周期状态、性能统计和初始化诊断 | 读取性能、批次统计、数据枚举性能、模型耗时 |
| INFO | 正常生命周期和重要状态变化 | 初始化完成、设备连接成功、场景切换、模型加载完成 |
| WARN | 可以恢复的异常或可选功能不可用 | 连接重试、雷达写入异常、热键初始化失败 |
| ERROR | 当前操作失败，但程序可以继续 | 模型文件读写失败、配置保存失败、服务端客户端异常 |
| FATAL | 当前进程不能继续，由调用方返回退出 | 设备初始化失败、统一观测数据面初始化失败 |
| OFF | 禁用通过统一入口发出的日志 | 不影响命令行帮助和交互提示 |

最低级别包含其上所有严重级别。例如 `debug` 显示 DEBUG 到 FATAL，不显示 TRACE。

FATAL **只记录日志，不主动终止进程**，退出和资源释放仍由调用方控制。

## 统一格式

```text
[14:35:20.123] [INFO] [启动] 初始化完成，PID=1234 模块基址=0x123456 日志级别=INFO
```

- 时间精确到毫秒，级别固定为 `TRACE` / `DEBUG` / `INFO` / `WARN` / `ERROR` / `FATAL`，模块名使用中文业务名。
- TRACE / DEBUG / INFO 写入 `stdout`；WARN / ERROR / FATAL 写入 `stderr`。
- 所有记录共用互斥锁，并在锁内完成整行写入和刷新，多线程日志不会互相穿插。
- 模块名和正文中的 CR/LF 会转义为 `\r` / `\n`，保证一条记录始终占一行；消息尾部换行自动去重。
- 日志宏先判断级别，再求值格式参数。关闭级别时，大对象复制、地址解析和字符串构造不会执行。
- 多次拼接的长诊断使用 `app_log::Message` 组装后一次性调用 `app_log::Write`。
- 动态字符串不要直接作为格式串；使用 `LOG_ERROR("配置", "%s", message.c_str())`。

## 中文与编码规范

- 桌面工程和 `RadarServer` 均使用 `/utf-8` 编译；项目源文件统一为 UTF-8。
- 桌面端和 `RadarServer` 启动时都将控制台输入/输出代码页切换为 `CP_UTF8`，日志正文始终按 UTF-8 字节输出。
- 重定向到文件或管道时输出不含控制符的纯 UTF-8 文本，可直接由 PowerShell、VS Code 和常见日志工具读取。
- 交互终端会自动为级别标签着色：TRACE 灰色、DEBUG 青色、INFO 绿色、WARN 黄色、ERROR 红色、FATAL 红色加粗。重定向输出、无法启用虚拟终端处理的旧控制台不添加 ANSI 转义码；设置 `NO_COLOR=1` 可关闭自动着色。
- 测试或嵌入场景可通过 `app_log::SetColorMode(ColorMode::Auto | Always | Never)` 控制颜色，不影响日志正文和级别。
- 日志描述、字段标签和错误原因使用中文；`PID`、`RVA`、`TID`、`CR3`、`IOCTL`、`FPS`、`Hz`、`ms`、`HTTP`、`WebSocket`、`ATK` 等技术标识保持原样。
- `Config.ini` 的 `LogLevel` 仍为 ASCII 值，兼容旧配置；读取配置时保留 BOM 与旧编码处理逻辑。

```cpp
#include "Function/Logger.h"

LOG_INFO("启动", "初始化完成，PID=%d", pid);
LOG_WARN("设备", "连接失败，Win32 错误码=%lu", error);
LOG_DEBUG("读取性能", "频率=%.1fHz 读取耗时=%.1fms", hz, readMs);

if (app_log::IsEnabled(app_log::Level::Trace)) {
    app_log::Message message;
    message.Append("待绘制=%zu", count);
    message.Append(" 场景=%d", scene);
    app_log::Write(app_log::Level::Trace, "绘制明细", message.Text());
}
```

## 接入边界

- 桌面端启动、设备、输入、内存、坐标解码、位置捕获、采集、绘制、瞄准、菜单、模型、雷达、场景和观测日志均已接入统一入口。
- `RadarServer` 的快照校验、客户端处理、监听状态、参数错误和启动地址日志均已接入统一入口。
- 坐标/密钥/保护诊断不再直接写 `stdout` 或 `stderr`，统一受日志级别控制；原有诊断节流和 `AFG_POSITION_*` 开关保留。
- `Memory/pch.h` 的旧 `LOG(...)` 仅作为兼容宏保留，映射为 `LOG_DEBUG("旧版兼容", ...)`；新代码必须使用明确的 `LOG_*` 宏。
- `--help`、交互式模式选择、设备串输入提示等命令行界面文本保持直接输出，不附加时间戳，也不受 `OFF` 影响；其错误仍使用统一日志格式。
- 第三方库（Dear ImGui、FreeType、nlohmann/json、VMMDLL/LeechCore 等）内部输出不在项目日志框架控制范围内。
- 高频日志保留原有节流：周期摘要默认在 DEBUG 显示，场景切换在 INFO 显示，启动等待提示每 5 秒最多一次。

## 验证

```powershell
pwsh -NoProfile -File .\tests\RunLoggerTests.ps1
```

测试覆盖全部级别阈值、跨编译单元共享设置、级别解析、关闭日志时参数不求值、stdout/stderr 路由、长消息与换行处理、中文 UTF-8 输出、彩色级别标签、分段拼装、8 线程 800 条并发记录，以及配置保存/加载、旧编码兼容和手动重载。

```text
PASS: Logger 9 groups (levels, parsing, filtering/routing, formatting, color, off, concurrency, config parsing, persistence); 800 concurrent records
```

完整构建后可直接检查 EXE 的实际输出编码：

```powershell
$out = Join-Path $PWD "_scratch\help-utf8.txt"
Start-Process .\x64\Release\AFG-Cheat-SJZ.exe -ArgumentList '--help' `
  -RedirectStandardOutput $out -Wait
$bytes = [IO.File]::ReadAllBytes($out)
[Text.UTF8Encoding]::new($false, $true).GetString($bytes)
```
