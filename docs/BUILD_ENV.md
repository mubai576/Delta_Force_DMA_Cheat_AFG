# 构建环境说明

本文记录在干净 Windows 环境中构建本项目所需工具链、第三方依赖与运行时文件。工程由 Visual Studio 2022（`v143` 工具集）与 Windows SDK 10.0 构建，目标平台 `x64`。

## 1. 工具链

- Visual Studio 2022 / Build Tools，安装 MSVC `v143` 与 Windows 10/11 SDK。
- MSBuild 可用路径示例：`C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe`。
- DirectX SDK（June 2010）：工程可执行文件需要，头文件与库按 `$(DXSDK_DIR)` 或默认路径提供。

## 2. 第三方库

工程引用 `$(SolutionDir)..\deps\vcpkg\installed\x64-windows` 下的依赖（路径可在环境中覆盖）：

| 库 | 用途 |
|---|---|
| boost（asio / beast / optional） | `Radar/Radar.cpp` 的 WebSocket 客户端 |
| zlib（`libz.lib`） | JSON/地图数据压缩与解码 |
| libqrencode（`qrencode.lib`） | 外部地图推送二维码 |
| freetype（`freetype.lib`） | ImGui 字体栅格化 |

`Physx 4.1` 头文件位于 `Physx 4.1\include`，预编译库放在 `Physx 4.1\lib\release`，工程期望与链接库同名的五个文件：

- `PhysX_64.lib`
- `PhysXCommon_64.lib`
- `PhysXFoundation_64.lib`
- `PhysXCooking_64.lib`
- `PhysXExtensions_static_64.lib`

这些库应使用 `/MD` 运行库构建，与工程默认设置一致。

## 3. 界面资源

工程登记了 `Imgui\IMGUI\texture.h` 与 `Imgui\IMGUI\font.h`（嵌入图片/字体数组）。仓库源码树中如缺少这两个头文件，需要从资源包补齐，或使用与当前界面匹配的合法 C 头文件占位。资源头文件必须保持可被 MSVC 正确解析的 UTF-8 编码与数组定义。

桌面工程和 `RadarServer` 均使用 `/utf-8` 编译，项目 C/C++ 源文件统一保存为 UTF-8；不要新增 GBK/GB18030 源码文件，否则中文日志和标识符会在执行字符集中产生乱码。

配置读取器会将以 GBK/GB18030 保存的旧版 `Config.ini`、`WeaponConfig.ini` 自动转换为 UTF-8 后匹配中文键；新写入的配置统一使用 UTF-8。

`Imgui/image/`、`web/avatars/`、`LModes/` 等目录保存界面图片、角色头像与地图模型数据；这些大体积资源在本仓库中按本地资源管理。

## 4. 运行时 DLL

运行目录（例如 `x64\Release\`）需要以下运行库放在可执行文件同目录或系统搜索路径中：

- `vmm.dll`、`leechcore.dll`（ATK 后端经 VMM 接入时必须）
- `ATK.dll`、`leechcore_device_atk.dll`（ATK 设备适配必需）
- `msquic.dll`（ATK QUIC 模式必需）
- Npcap `wpcap.dll`（ATK L2 且 `backend=npcap` 时必需，通常位于 `%SystemRoot%\System32\Npcap\wpcap.dll`；选择 L2 模式时若缺失，程序会自动下载并启动 Npcap 安装程序）
- `freetype.dll` 及其依赖 `libpng16.dll`、`bz2.dll`、`brotlidec.dll`、`brotlicommon.dll`
- `qrencode.dll`、`libz.dll`
- `PhysX.dll`、`PhysXCommon.dll`、`PhysXCooking.dll`、`PhysXFoundation.dll`

详见 [Driver/ATKF1/README.md](../Driver/ATKF1/README.md)。

## 5. 编译命令

```powershell
$msbuild = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe"
$sln = (Get-ChildItem -File *.sln | Select-Object -First 1).FullName
& $msbuild $sln -p:Configuration=Release -p:Platform=x64 -m
```

构建产物默认输出到 `x64\Release\`，编译中间产物按项目隔离在 `x64\Release\obj\<ProjectName>\`（Debug 配置对应 `x64\Debug\obj\<ProjectName>\`）。如需避免覆盖正在运行的可执行文件，可指定临时输出目录：

```powershell
& $msbuild $sln -p:Configuration=Release -p:Platform=x64 -m `
  "-p:OutDir=$PWD\_scratch\build-check\bin\" "-p:IntDir=$PWD\_scratch\build-check\obj\"
```

工具脚本 `tools\BuildDualBackend.ps1` 已同步为仅构建 ATK 运行库输出目录；旧 DMA / IntelLocal 后端已移除。
