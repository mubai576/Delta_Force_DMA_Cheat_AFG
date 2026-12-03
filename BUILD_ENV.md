# 编译环境修复记录（2026-12-01）

本仓库源码树缺少若干**第三方依赖和资源头文件**，在一台干净机器上无法直接编译。
以下记录本次为跑通 `Release | x64` 编译所做的全部补齐工作。

## 结果

- `MSBuild AFG-Cheat-SJZ.sln /p:Configuration=Release /p:Platform=x64` **编译链接通过**
- 产物：`x64\Release\AFG-Cheat-SJZ.exe`
- 实机运行未验证（需要 DMA 环境，`VMM.dll` 需由使用者自行提供并放在 exe 同目录）

## 1. DirectX SDK (June 2010)

工程硬编码依赖 `C:\Program Files (x86)\Microsoft DirectX SDK (June 2010)`。
官方安装包在该机器上会报 **S1023**（系统已有更新版 VC++2010 运行库，SDK 自带的旧 redist 装不上）。

处理方式：不运行安装程序，直接从 `DXSDK_Jun10.exe` 中提取内嵌 CAB（偏移 391168，大小 512847737），
用 `expand.exe` 解出 `DXSDK\Include` 与 `DXSDK\Lib`，拷贝到上述路径。只装了头文件和库，
运行时用的 `d3dx11_43.dll` / `D3DCOMPILER_43.dll` 系统里本来就有。

## 2. 生成的占位资源头（原文件缺失）

`AFG-Cheat-SJZ.vcxproj` 里登记了 `Imgui\IMGUI\texture.h` 和 `Imgui\IMGUI\font.h`，
但源码树中没有这两个文件（是嵌入图片/字体的字节数组），全盘也找不到。
本次用 `tools\gen_missing_assets.py` 生成占位版本：

- `texture.h`：全部为合法的 1×1 透明 PNG；`playermoder_size`（菜单人形展示图，228×409）为深色占位面板
- `font.h`：用系统字体替代原嵌入字体
  - `icomoon` / `icomoon_sizeof` → Webdings（"字母→图标"映射，替代原 icomoon 图标字体）
  - `weapon_icon` → Wingdings
  - `pixel_7_small` → Lucida Console

**视觉副作用**：菜单图标、武器图标与原来不同；拿到原始资源后直接覆盖这两个文件即可恢复。

同时在 `ImguiBase\imguibase.cpp` 里加了一行 `cfg.FontDataOwnedByAtlas = false;`，
避免 ImGui 在销毁时 `free()` 静态字体数组。

## 3. 第三方库（vcpkg，x64-windows 动态）

安装在 `D:\Project\DeltaForce\deps\vcpkg`（工程里用 `$(SolutionDir)..\deps\vcpkg` 引用）：

| 库 | 用途 | 端口 |
|---|---|---|
| boost 1.92（asio/beast/optional） | `Radar\Radar.cpp` 的 WebSocket 客户端 | boost-asio / boost-beast / boost-optional |
| zlib (`libz.lib`) | Radar 数据压缩 | zlib |
| libqrencode (`qrencode.lib`) | Radar 二维码 | libqrencode |
| freetype (`freetype.lib`) | ImGui 字体栅格化（工程只有头文件，没有库） | freetype |

`AFG-Cheat-SJZ.vcxproj` 中对应修改：
- `IncludePath` / `LibraryPath` 最前面加 `$(SolutionDir)..\deps\vcpkg\installed\x64-windows\{include,lib}`
- `AdditionalDependencies` 追加 `qrencode.lib;libz.lib;`

## 4. PhysX 4.1

工程只有 `Physx 4.1\include`，没有库。NVIDIA GitHub 的 4.1 分支不含预编译库，因此从源码编译：

```bat
git clone --depth 1 --branch 4.1 https://github.com/NVIDIAGameWorks/PhysX.git deps\PhysX
set PHYSX_ROOT_DIR=<...>\deps\PhysX\physx
set PM_CMakeModules_PATH=<...>\deps\PhysX\externals\CMakeModules
set PM_PxShared_PATH=<...>\deps\PhysX\pxshared
cmake -S deps\PhysX\physx\compiler\public -B deps\PhysX-build -G "Visual Studio 17 2022" -A x64 ^
  -DTARGET_BUILD_PLATFORM=windows -DNV_USE_STATIC_WINCRT=OFF -DNV_USE_DEBUG_WINCRT=OFF ^
  -DPHYSX_ROOT_DIR=%PHYSX_ROOT_DIR% ^
  -DPX_OUTPUT_LIB_DIR=<...>\deps\PhysX-out\lib -DPX_OUTPUT_BIN_DIR=<...>\deps\PhysX-out\bin ^
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5
msbuild deps\PhysX-build\PhysXSDK.sln /p:Configuration=release /p:Platform=x64
```

`NV_USE_STATIC_WINCRT=OFF` 得到 `/MD` 版本（`win.x86_64.vc142.md`），与工程一致。
产物按工程期望的库名放进 `Physx 4.1\lib\relsase`：

- `PhysX.lib` → `PhysX_64.lib`
- `PhysXCommon.lib` → `PhysXCommon_64.lib`
- `PhysXFoundation.lib` → `PhysXFoundation_64.lib`
- `PhysXCooking.lib` → `PhysXCooking_64.lib`
- `PhysXExtensions_static.lib` → `PhysXExtensions_static_64.lib`

## 5. 运行时 DLL（已复制到 `x64\Release`）

`qrencode.dll`、`libz.dll`、`freetype.dll`、`libpng16.dll`、`bz2.dll`、`brotlidec.dll`、`brotlicommon.dll`（freetype 的依赖）、
`PhysX.dll`、`PhysXCommon.dll`、`PhysXCooking.dll`、`PhysXFoundation.dll`

仍需使用者自备：`VMM.dll`（DMA 驱动栈，放在 exe 同目录）。

## 重新编译

```powershell
& "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe" `
  "D:\Project\DeltaForce\Delta_Force_DMA_Cheat_AFG\AFG-Cheat-SJZ.sln" `
  -p:Configuration=Release -p:Platform=x64 -m
```
