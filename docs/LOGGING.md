# 日志分级

通用日志入口：`Function/Logger.h`，无需新增第三方库，默认最低级别为 **INFO**。

## 设置页

进入 **设置 → 日志输出 → 日志输出级别**，可选择 TRACE / DEBUG / INFO / WARN / ERROR / FATAL / OFF，切换立即生效，无需重启；卡片同时显示当前生效级别。

- 点击“保存全部配置”后，`SaveConfig` 通过 `WriteConfigLevel` 将当前级别作为 ASCII 项写入同一个临时文件。文件关闭成功后再替换 `Config.ini`，保留原有配置编码。
- 启动时优先使用显式 `--log-level`，否则读取 `Config.ini`；旧配置没有此项、文件缺失或级别无效时使用 INFO。
- 启动后的配置自动加载不会覆盖显式命令行级别；在设置页选择新级别或点击“重新加载配置”可主动修改当前级别。
- “重新加载配置”恢复保存的级别；旧配置没有此项或值无效时保持当前级别。
- 级别只影响接入统一入口的日志，未迁移的直接输出不受影响。

## 级别约定

| 级别 | 使用场景 | 已整理的输出示例 |
|---|---|---|
| TRACE | 逐对象、逐点、地址链和线程明细，排查时短时开启 | MAPOBJ、DETAIL、IO-THREAD、AIM-PT、菜单预览位置 |
| DEBUG | 周期状态、性能统计、初始化诊断 | READ-FPS、SIO、GETDATA-IO、DRAW、SCENE-STAT、线程 ID、模型数量/耗时 |
| INFO | 正常生命周期和重要状态变化 | 初始化完成、连接成功、场景/地图切换、模型加载/保存完成 |
| WARN | 可以恢复的异常或可选功能不可用 | 连接重试、地图通信异常、热键初始化失败 |
| ERROR | 当前操作失败，但程序可以继续 | 模型文件读取/写入失败、设备配置失败 |
| FATAL | 当前进程不能继续，由调用方返回退出 | 启动依赖缺失、设备初始化失败、启动期间设备断开 |
| OFF | 禁用通过统一入口发出的日志 | 不影响命令行帮助、交互提示和参数错误 |

最低级别包含其上所有严重级别。例如 `debug` 显示 DEBUG 到 FATAL，不显示 TRACE。
FATAL **只打印日志，不主动终止进程**，退出和资源释放仍由调用方控制。

## 启动参数

```powershell
$exe = (Get-ChildItem -File .\x64\Release\*.exe | Where-Object { $_.Name -notmatch 'Test' } | Select-Object -First 1).FullName

# 显式选择 INFO：只看重要状态和异常（不指定时沿用保存值）
& $exe --log-level info

# 查看周期摘要、性能统计
& $exe --log-level debug

# 查看详细诊断；输出量较大，建议仅短时使用
& $exe --log-level trace

# 只看警告及以上
& $exe --log-level warn
```

参数可以与原有启动参数组合；级别名不区分大小写，`warning` 等价于 `warn`。
缺失或无效的级别会提示错误并返回退出码 `2`，不会连接设备。

## 输出格式与编码规范

```text
[14:35:20.123] [INFO] [Startup] 初始化完成，PID=1234 模块=0x123456 日志级别=INFO
```

- TRACE / DEBUG / INFO 写入 `stdout`；WARN / ERROR / FATAL 写入 `stderr`。
- 各日志记录共用互斥锁，一条记录整体输出并刷新，避免统一入口的多线程消息相互穿插。
- 记录在输出锁外拼装。模块名和正文中的换行转义为 `\n` / `\r`，消息尾部换行自动去重。动态级别表达式只求值一次。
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

- 已迁移通用启动状态、采集/绘制/控制的周期诊断、场景状态、模型管理、地图及内存层的通用日志。
- `Memory/pch.h` 的旧 `LOG(...)` 保留兼容，按 DEBUG 输出，新代码使用明确级别和模块名。
- 坐标解码、密钥/保护诊断模块及其直接输出未修改；这些输出暂不受 `--log-level` 控制。
- 第三方库内部日志及原有非 UTF-8 配置文件实现中的直接 `cerr` 输出未迁移；`off` 不会屏蔽这些未接入的输出。
- CLI 帮助、交互菜单和参数错误不是运行日志，保持直接输出。
- 原有诊断节流保留；默认隐藏周期摘要，场景/地图 INFO 仅在状态变化时输出，启动等待提示每 5 秒最多一次。

## 验证

```powershell
pwsh -NoProfile -File .\tests\RunLoggerTests.ps1
```

本机 PowerShell 7 未加入 PATH 时，使用已存在的完整路径调用即可。测试覆盖全部级别阈值、跨编译单元共享设置、参数解析、关闭日志的参数不求值、stdout/stderr 路由、长消息/换行处理、分段拼装、跨编译单元 8 线程 800 条日志完整且互不穿插，以及配置保存/加载、旧编码字节保留、旧/缺失/无效配置回退与手动重载。

```text
PASS: Logger 8 groups (levels, parsing, filtering/routing, formatting, off, concurrency, config parsing, persistence); 800 concurrent records
```

验证时可在临时输出目录执行 Release / Debug x64 构建，避免覆盖正在运行的程序：

```powershell
$msbuild = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe"
$sln = (Get-ChildItem -File *.sln | Select-Object -First 1).FullName
& $msbuild $sln -p:Configuration=Release -p:Platform=x64 -m `
  "-p:OutDir=$PWD\_scratch\build-check\bin\" "-p:IntDir=$PWD\_scratch\build-check\obj\"
```
