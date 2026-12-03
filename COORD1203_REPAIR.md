# 解密1203 信息读取修复记录

本次将 [参考解密实现](../解密1203/src/coord_decoder.hpp) 接入目标项目的 DMA Reader，修复与参考版本对应的世界遍历、坐标读取和名称缓存链路。新版偏移仅用于国服分支；国际服、台服继续使用各自偏移。

## 修复内容

| 环节 | 原问题 | 本次处理 |
|---|---|---|
| 世界入口 | 仍用旧版 GWorld RVA | 国服更新为 `0x1E11E3D8` |
| 对象遍历 | 依赖旧 NetDriver 数组，且混用 World.StreamingLevels 与 ULevel.Actors | 从 World `+0x158` 的 Levels 遍历关卡，读取 Level `+0x98` 数组及 `+0xA0` 数量 |
| 名称 ID | 读取 Actor `+0x24` | 国服使用参考提供的 `+0x1C` |
| 根组件 | 指针高位标记被当作地址 | Actor `+0x180` 读取后保留低 40 位 |
| 场景对象坐标 | 直接读取旧 RelativeLocation | 读取组件 `+0x220` 的 16 字节块，按 `+0x240` 的 handler 分流 |
| 角色网格 | 加密 Translation 直接用于骨骼矩阵 | 对 Mesh 基址调用组件解码，仅回填 `FActor.Translation` 的 XYZ，保留 Rotation/Scale |
| 动态密钥 | 没有接入新版取钥 | 接入链式密钥、快照元数据校验及独立双采样；确认时同时比较节点数 |
| 密钥缓存 | 参考实现确认后可长期复用同代密钥 | 每次坐标捕获重置密钥样本，再独立确认，避免同代密钥变化后继续使用旧值 |
| DMA Reader | CR3 模式未处理跨虚拟页的物理不连续，部分调用忽略读取失败 | 每页重新转换，使用 NOCACHE 并要求读满；读取期间会话变化返回失败 |
| 名称池 | 固定旧 RVA、忽略短读、失败永久缓存为 None | 旧 RVA 验证首项 None；失败后按现有特征码扫描可执行 PE 段并验证候选；仅缓存成功名称，失败 500ms 后可重试 |
| 初始化 | NetDriver 在控制器回退前尚未赋值、GameInstance 使用上一轮 UWorld | 提前初始化 NetDriver，使用本轮 UWorld；GameData 字段初始化为零 |
| 分散读取 | 融合路径准备 4 字节 FName 却向 int 读 8 字节 | 统一使用目标字段实际大小；角色变换短读时过滤对象，始终清除 scatter 批次 |

## 代码位置

- [移植的六个参考头文件](Read/Coord1203/coord_decoder.hpp)：坐标算术、key 链、backend、偏移、类型和快照路由。除快照样本重置与节点数确认外保留参考逻辑。
- [CoordinateReader.hpp](Read/CoordinateReader.hpp)：纯 Reader 坐标入口，校验版本签名、handler 稳定性、有限数及全零坐标；保留单个轴为零的有效坐标。
- [Coordinates.cpp](Read/Coordinates.cpp)：DMA 适配与各线程解码器；绑定进程、模块、DMA handle、CR3 模式和世界身份。
- [ExactReader.hpp](Memory/ExactReader.hpp) 与 [Mem.cpp](Memory/Mem.cpp)：完整读取和逐页地址转换。
- [NamePool.hpp](Function/NamePool.hpp) 与 [Function.cpp](Function/Function.cpp)：名称池验证/定位、长度检查、缓存和偏移入口。
- [Read.cpp](Read/Read.cpp) 与 [Update.cpp](Update/Update.cpp)：关卡遍历、各类对象坐标、角色网格解码与过滤。
- [Menu.cpp](Menu/Menu.cpp)：换号重连调用新的线程安全清缓存入口。

## 验证结果

- Visual Studio 2022 / MSVC v143 / C++17 / `Release|x64` 完整构建成功，输出 [AFG-Cheat-SJZ.exe](x64/Release/AFG-Cheat-SJZ.exe)。构建记录见 [coord1203-build.log](coord1203-build.log)。构建结果为 0 个错误、22 个警告；原有 `/sdl` 与 `/GS-` 配置、字符串窄化等警告仍存在。
- [名称池回归测试](tests/NamePoolTests.cpp)：14 组通过，包含全部九类字符 XOR 分支、跨块签名、负 RIP 位移、坏页/短读重试、身份变化和 8 线程 4000 次 Resolve + 300 次 Clear。
- [完整读取回归测试](tests/ExactReaderTests.cpp)：虚拟读取、不连续的四页物理读取、输出拼接、翻译失败、短读失败、空指针/地址/大小边界均通过。
- [坐标解密回归测试](tests/CoordinateReaderTests.cpp)：8/8 组通过，覆盖固定 backend 向量、key 0/1、sizeTag 8/16、key 链失败语义、明文/handler 校验、版本门控、CurrentValue direct-index、fast flag、快照双采样、metadata 归属和 generation/key/count 变化。测试以 MSVC C++17 `/W4` 编译，存在 6 条常量条件警告，0 个测试失败。
- 修改差异已检查；本次本地提交包含读取修复、离线测试，以及相关偏移和构建文档。

## 复现命令

在项目目录执行：

```powershell
& "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe" `
  .\AFG-Cheat-SJZ.sln -p:Configuration=Release -p:Platform=x64 -m

powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tests\RunNamePoolTests.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tests\RunExactReaderTests.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tests\RunCoordinateTests.ps1
```

本工程同时存在 UTF-8 源文件与 GBK 资源头文件。触及的 UTF-8 源文件保留 BOM，由编译器逐文件识别编码；整工程强制 `/utf-8` 会使原有资源头文件解析失败。

## 运行诊断与实际验证边界

本轮完成了源码修复、离线回归及编译，尚未进行真实 DMA 设备与目标游戏进程联调。运行日志区分以下断点：

- `[Coord1203] world=... levels=... actors=...`：可观察世界入口和枚举结果；每 5 秒输出一次。
- `[NamePool] ... validated ...`：候选池通过首项 None 验证；定位不成功会输出分片扫描/布局诊断并继续重试。参考工程没有提供新版 NamePool RVA，本次沿用已有签名作候选定位，没有填入推测地址。
- `[Coord1203] component=... decode=...`：坐标读取、版本签名、metadata 归属或快照不稳定等原因；每线程限频输出。

快照捕获每次最多尝试 4 次，再尝试参考的 CurrentValue 路由；竞争导致本轮失败的对象留待下轮重试。同步 DMA 调用本身耗时由底层决定。没有显式 TLS 指针时不启用要求 TLS 的 fast-inline 路由；参考仍未实现的 key-one callback 路由保持明确失败。

本次没有新的证据可更新矩阵全局 RVA，因此国服使用既有 CameraManager 投影路径。名称池仅支持现有证据对应的 `blocks+8 / ID>>18 / header>>6` 窄字符布局；相机、物品行、血量等既有 SDK/未确认偏移的实机正确性，仍需实际目标版本验证。编译和模拟内存测试不等同于游戏内读取已通过。
