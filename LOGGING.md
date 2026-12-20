# 日志分级

通用日志入口：`Function/Logger.h`，无需新增第三方库，默认最低级别为 **INFO**。

## 设置页

进入 **设置 → 日志输出 → 日志输出级别**，可选择 TRACE / DEBUG / INFO / WARN / ERROR / FATAL / OFF。
切换立即生效，无需重启；卡片同时显示当前生效级别。

- 点击“保存全部配置”后，当前级别以 ASCII 项 `LogLevel=INFO`（或所选级别）保存到 `Config.ini`，不转换原有配置编码。
- 启动时优先使用显式 `--log-level`，否则读取 `Config.ini`；旧配置没有此项、文件缺失或级别无效时使用 INFO。
- 启动后的配置自动加载不会覆盖显式命令行级别；在设置页选择新级别或点击“重新加载配置”可主动修改当前级别。
- “重新加载配置”恢复保存的级别；旧配置没有此项或值无效时保持当前级别。
- 级别只影响接入统一入口的日志，未迁移的直接输出不受影响。

## 级别约定

| 级别 | 使用场景 | 已整理的输出示例 |
|---|---|---|
| TRACE | 逐对象、逐点、地址链和线程明细，排查时短时开启 | MAPOBJ、ESP-DETAIL、IO-THREAD、AIM-PT、菜单预览位置 |
| DEBUG | 周期状态、性能统计、初始化诊断 | READ-FPS、SIO、GETDATA-IO、DRAW、ESP-STAT、AIM-STAT、线程 ID、模型数量/耗时 |
| INFO | 正常生命周期和重要状态变化 | 初始化完成、连接成功、场景/地图切换、模型加载/保存完成 |
| WARN | 可以恢复的异常或可选功能不可用 | 连接重试、雷达通信异常、热键初始化失败 |
| ERROR | 当前操作失败，但程序可以继续 | 模型文件读取/写入失败、设备配置失败 |
| FATAL | 当前进程不能继续，由调用方返回退出 | 启动依赖缺失、设备初始化失败、启动期间设备断开 |
| OFF | 禁用通过统一入口发出的日志 | 不影响命令行帮助、交互提示和参数错误 |

最低级别包含其上所有严重级别。例如 `debug` 显示 DEBUG 到 FATAL，不显示 TRACE。
FATAL **只打印日志，不主动终止进程**，退出和资源释放仍由调用方控制。

## 启动参数

```powershell
# 显式选择 INFO：只看重要状态和异常（不指定时沿用保存值）
.\AFG-Cheat-SJZ.exe --log-level info

# 查看周期摘要、性能统计
.\AFG-Cheat-SJZ.exe --log-level debug

# 查看详细诊断；输出量较大，建议仅短时使用
.\AFG-Cheat-SJZ.exe --log-level trace

# 只看警告及以上
.\AFG-Cheat-SJZ.exe --log-level warn
```

参数可以与原有启动参数组合；级别名不区分大小写，`warning` 等价于 `warn`。
缺失或无效的级别会提示错误并返回退出码 `2`，不会连接设备。

## 输出格式与编码规范

```text
[14:35:20.123] [INFO] [Startup] 初始化完成，PID=1234 模块=0x123456 日志级别=INFO
```

- TRACE / DEBUG / INFO 写入 `stdout`；WARN / ERROR / FATAL 写入 `stderr`。
- 各日志记录共用互斥锁，一条记录整体输出并刷新，避免统一入口的多线程消息相互穿插。
- 消息尾部换行自动去重；内部换行转义为 `\n` / `\r`，确保一条记录占一行。
- 日志宏先检查级别，关闭的日志不会求值格式参数；诊断专用的统计/快照代码块也应显式检查级别。
- 多次 `printf` 拼成的一行，应使用 `app_log::Message` 拼装后一次性输出。
- 不要把变量字符串直接当格式串；使用 `LOG_ERROR("Config", "%s", message.c_str())`。
- 头文件不改变代码页、控制台模式或既有配置文件编码；保留已有文件编码。

```cpp
#include "Function/Logger.h"

LOG_INFO("Module", "初始化完成");
LOG_WARN("Module", "操作失败，error=%lu", error);
LOG_DEBUG("Perf", "耗时=%.2fms", elapsedMs);

if (app_log::IsEnabled(app_log::Level::Trace)) {
    app_log::Message message;
    message.Append("count=%zu", entries.size());
    for (const auto& entry : entries) message.Append(" %s", entry.c_str());
    app_log::Write(app_log::Level::Trace, "Details", message.Text());
}
```

## 整理范围与兼容

- 已迁移通用启动状态、采集/绘制/控制的周期诊断、场景状态、模型管理、雷达及内存层的通用日志。
- `Memory/pch.h` 的旧 `LOG(...)` 保留兼容，按 DEBUG 输出，新代码使用明确级别和模块名。
- 坐标解码、密钥/保护诊断模块及其直接输出未修改；这些输出暂不受 `--log-level` 控制。
- 第三方库内部日志及原有非 UTF-8 配置文件实现中的直接 `cerr` 输出未迁移。`off` 不会屏蔽这些未接入的输出。
- CLI 帮助、交互菜单和参数错误不是运行日志，保持直接输出。
- 原有诊断节流保留；默认隐藏周期摘要，场景/地图 INFO 仅在状态变化时输出，启动等待提示每 5 秒最多一次。

## 验证

```powershell
pwsh -NoProfile -File .\tests\RunLoggerTests.ps1
```

本机 PowerShell 7 未加入 PATH 时，使用已存在的完整路径：

```powershell
& "$env:LOCALAPPDATA\Temp\opencode\driver-sign-tools\pwsh\pwsh.exe" `
  -NoProfile -File .\tests\RunLoggerTests.ps1
```

测试覆盖全部级别阈值、跨编译单元共享设置、参数解析、关闭日志的参数不求值、
stdout/stderr 路由、长消息/换行处理、分段拼装以及跨编译单元的 8 个线程、800 条日志完整且互不穿插。
同时覆盖全部 7 档配置保存/加载、旧编码字节保留、旧/缺失/无效配置回退以及手动重载。

```text
PASS: Logger 8 groups (levels, parsing, filtering/routing, formatting, off, concurrency, config parsing, persistence); 800 concurrent records
```

本次验证：日志测试在 MSVC `/std:c++17 /W4 /WX` 下通过；Release / Debug x64 编译链接通过。
本次设置页改动的编译产物位于 `_scratch/logging-settings-release/bin/` 与 `_scratch/logging-settings-debug/bin/`，不覆盖正在运行的主程序。
检查了配置往返、运行时切换、CLI 帮助及错误参数，未启动设备连接或进行界面点击/游戏内实测。

```powershell
& "C:\BuildTools\MSBuild\Current\Bin\MSBuild.exe" .\AFG-Cheat-SJZ.sln `
  -p:Configuration=Release -p:Platform=x64 -m `
  "-p:OutDir=$PWD\_scratch\logging-settings-release\bin\" `
  "-p:IntDir=$PWD\_scratch\logging-settings-release\obj\"
# Debug 使用 -p:Configuration=Debug，并将输出路径中的 release 改为 debug。
```
