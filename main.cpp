#include <iostream>
#include <cstdio>
#include <string>
#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <optional>
#include <windows.h>
#pragma comment(lib,"advapi32.lib")
#include "main.h"
#include "ImguiBase/imguibase.h"
#include "Memory/Mem.h"
#include "Memory/AtkBackend.h"
#include "Memory/BackendConfig.h"
#include "Function/Function.h"
#include "Read/Read.h"
#include "Read/PositionCapture.h"
#include "RTModel/RTModel.h"
#include "AimBot/AimBot.h"
#include "Function/Logger.h"
#include "Function/LoggerConfig.h"
#include "Acquisition/Pipelines/CameraPipeline.h"
#include "App/ObservationAccess.h"
#include "App/ObservationRuntime.h"
#include "Platform/Atk/AtkEventBus.h"
#include "Platform/Atk/AtkFeatureRuntime.h"
#include "Platform/Atk/AtkVmExitClient.h"
#include "Platform/Memory/Atk/AtkMemorySession.h"

// ---- Little Code Sauce: 启动即提权到 High（读 ACE 保护进程必需）----
#include <sddl.h>
#pragma comment(lib,"advapi32.lib")
// 调整当前进程令牌的完整性级别，避免普通权限进程无法访问受保护的目标。
static bool ElevateToHigh(){
    HANDLE t=nullptr;
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_ADJUST_DEFAULT|TOKEN_QUERY,&t)) return false;
    BYTE sb[64]={0}; PSID ps=sb;
    SID_IDENTIFIER_AUTHORITY nt={SECURITY_MANDATORY_LABEL_AUTHORITY};
    InitializeSid(ps,&nt,1);
    *GetSidSubAuthority(ps,0)=SECURITY_MANDATORY_HIGH_RID; // 0x3000
    TOKEN_MANDATORY_LABEL tml={0};
    tml.Label.Attributes=SE_GROUP_INTEGRITY;
    tml.Label.Sid=ps;
    BOOL ok=SetTokenInformation(t,TokenIntegrityLevel,&tml,(DWORD)(sizeof(tml)+GetLengthSid(ps)));
    DWORD e=GetLastError();
    CloseHandle(t);
    if(ok){ LOG_INFO("权限", "已提权到 High 完整性级别。"); }
    else { LOG_WARN("权限", "提权到 High 失败，Win32 错误码=%lu（请以管理员身份启动）。", e); }
    return ok;
}

static void UseExecutableDirectoryAsWorkingDirectory() {
    wchar_t exePath[MAX_PATH]{};
    const DWORD length =
        GetModuleFileNameW(nullptr, exePath, static_cast<DWORD>(std::size(exePath)));
    if (length == 0u || length >= std::size(exePath)) return;
    std::error_code error;
    std::filesystem::current_path(
        std::filesystem::path(exePath).parent_path(), error);
}

static HANDLE g_singleInstanceMutex = nullptr;

static bool AcquireSingleInstance() {
    HANDLE mutex = CreateMutexW(
        nullptr, FALSE, L"Local\\AFG-Cheat-SJZ.SingleInstance");
    if (!mutex) return true;
    if (GetLastError() != ERROR_ALREADY_EXISTS) {
        g_singleInstanceMutex = mutex;
        return true;
    }

    CloseHandle(mutex);
    for (int attempt = 0; attempt < 30; ++attempt) {
        HWND existing = FindWindowW(
            kAfgOverlayClassName, kAfgOverlayWindowTitle);
        if (existing) {
            ShowWindow(existing, SW_SHOW);
            SetWindowPos(existing, HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
            PostMessageW(existing, kAfgShowMenuMessage, 0, 0);
            SetForegroundWindow(existing);
            break;
        }
        Sleep(100);
    }
    return false;
}

static const char* Process = "DeltaForceClient-Win64-Shipping.exe";
std::filesystem::path currentDir;

// 为当前进程启用 SeDebugPrivilege，供进程查询与后续内存后端使用。
static bool EnableDebugPrivilege() {
    HANDLE h = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &h)) return false;
    LUID luid{};
    if (!LookupPrivilegeValueW(nullptr, SE_DEBUG_NAME, &luid)) { CloseHandle(h); return false; }
    TOKEN_PRIVILEGES tp{};
    tp.PrivilegeCount = 1;
    tp.Privileges[0].Luid = luid;
    tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    BOOL ok = AdjustTokenPrivileges(h, FALSE, &tp, sizeof(tp), nullptr, nullptr);
    DWORD err = GetLastError();
    CloseHandle(h);
    return ok && err == ERROR_SUCCESS;
}

namespace {
// 以下辅助函数只处理命令行、交互式 ATK 模式选择和 Backend.ini 兼容解析，
// 不在函数内部启动采集线程。
void PrintUsage() {
    std::cout << "用法：AFG-Cheat-SJZ.exe [--backend atk|local|quic|l2|vmcall] [--atk-device <设备串>] [--probe]\n"
                 "  --backend atk              使用 Backend.ini 中保存的 ATK 连接方式\n"
                 "  --backend local            本地命名管道 \\\\.\\pipe\\ATK_Control_v1（设备串：atk）\n"
                 "  --backend quic             远程 ATKd.exe（设备串：atk://quic=HOST:PORT[,...]）\n"
                 "  --backend l2               以太网 / Npcap（设备串：atk://l2=<auto|MAC>,backend=npcap[,...]）\n"
                 "  --backend vmcall           本地 ATKd 管理 + 鉴权 VMCALL 功能直调\n"
                 "  --atk-device <设备串>      直接指定 ATK 设备串\n"
                 "  --probe                    验证设备连接、VMCALL 数据面与环形事件总线，不进入采集与界面\n"
                 "  --log-level <级别>         trace|debug|info|warn|error|fatal|off；默认读取 Config.ini，否则为 info\n"
                 "  --help, -h                 显示本帮助\n"
                 "Backend.ini 可使用 AtkMode=local|quic|l2|vmcall、AtkLocal、AtkQuic、AtkL2、AtkVmcall、AtkDevice。\n"
                 "兼容旧参数：--backend atkf1、--atkf1-device、Backend=atkf1、Atkf1Device。\n";
}

std::string Trim(std::string text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

std::string LowerAscii(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return text;
}

bool ReadInputLine(const char* prompt, std::string& output) {
    std::cout << prompt << std::flush;
    std::string line;
    if (!std::getline(std::cin, line)) {
        std::cout << "\n";
        return false;
    }
    output = Trim(line);
    return true;
}

bool ParseModeValue(const std::string& text, atk_backend::Mode& mode) {
    const std::string value = LowerAscii(text);
    if (value == "local" || value == "atk-local" || value == "atk_local") {
        mode = atk_backend::Mode::Local;
        return true;
    }
    if (value == "quic" || value == "atk-quic" || value == "atk_quic") {
        mode = atk_backend::Mode::Quic;
        return true;
    }
    if (value == "l2" || value == "atk-l2" || value == "atk_l2") {
        mode = atk_backend::Mode::L2;
        return true;
    }
    if (value == "vmcall" || value == "vmexit" ||
        value == "atk-vmcall" || value == "atk_vmcall") {
        mode = atk_backend::Mode::Vmcall;
        return true;
    }
    return false;
}

bool PromptMode(atk_backend::Mode& mode) {
    // 原地循环直到获得合法模式；输入流结束或调用方取消时返回 false。
    while (true) {
        std::cout << "请选择 ATK 驱动模式:\n"
                     " 1. ATK 本地模式 (命名管道 \\\\.\\pipe\\ATK_Control_v1)\n"
                     " 2. ATK QUIC 模式 (远程 ATKd.exe)\n"
                     " 3. ATK L2 模式 (以太网 / Npcap)\n"
                     " 4. ATK VMCALL 模式 (本地 ATKd 管理 + 鉴权 VMCALL 功能直调)\n"
                     "> " << std::flush;
        std::string line;
        if (!std::getline(std::cin, line)) {
            std::cout << "\n";
            return false;
        }
        line = Trim(line);
        if (line.empty() || line == "1") {
            mode = atk_backend::Mode::Local;
            return true;
        }
        if (line == "2") {
            mode = atk_backend::Mode::Quic;
            return true;
        }
        if (line == "3") {
            mode = atk_backend::Mode::L2;
            return true;
        }
        if (line == "4") {
            mode = atk_backend::Mode::Vmcall;
            return true;
        }
        if (ParseModeValue(line, mode)) return true;
        std::cout << "无效选择，请输入 1/2/3/4。\n";
    }
}

bool LooksLikeAtkSpec(const std::string& line) {
    if (line == "atk") return true;
    if (line.size() <= 3u || _strnicmp(line.c_str(), "atk", 3u) != 0) return false;
    return line[3] == ':' || line[3] == '/';
}

std::string PromptDeviceSpec(atk_backend::Mode mode, const std::string& saved) {
    // 允许用户输入简写；统一补全为 atk:// 设备串后再交给后端校验，
    // 避免同一配置在交互输入与配置文件两条路径出现不同格式。
    if (mode == atk_backend::Mode::Vmcall) {
        return atk_backend::kDefaultVmcallDeviceSpec;
    }
    const std::string fallback = saved.empty()
        ? (mode == atk_backend::Mode::Local ? "atk"
           : mode == atk_backend::Mode::L2 ? "atk://l2=auto,backend=npcap"
                                           : std::string())
        : saved;
    while (true) {
        std::string prompt;
        if (mode == atk_backend::Mode::Local) {
            prompt = "请输入 ATK 本地设备串";
        } else if (mode == atk_backend::Mode::Quic) {
            prompt = "请输入 ATKd QUIC 地址（HOST:PORT 或完整 atk://quic=... 设备串）";
        } else {
            prompt = "请输入 ATK L2 设备串（auto / MAC / 完整 atk://l2=...）";
        }
        if (!fallback.empty()) prompt += " [" + fallback + "]";
        prompt += ": ";
        std::string line;
        if (!ReadInputLine(prompt.c_str(), line)) return {};
        if (line.empty()) {
            if (fallback.empty()) {
                std::cout << "输入不能为空。\n";
                continue;
            }
            line = fallback;
        }
        std::string spec;
        if (mode == atk_backend::Mode::Local) {
            spec = line;
        } else if (mode == atk_backend::Mode::Quic) {
            if (LooksLikeAtkSpec(line)) {
                spec = line;
            } else {
                spec = "atk://quic=" + line;
            }
        } else {
            if (LooksLikeAtkSpec(line)) {
                spec = line;
            } else if (line.rfind("l2=", 0u) == 0u) {
                spec = "atk://" + line;
            } else {
                spec = "atk://l2=" + line;
            }
        }
        if (!atk_backend::IsAtkDeviceSpec(spec.c_str())) {
            std::cout << "设备串无效：必须以 atk 开头且长度小于 260 字节。\n";
            continue;
        }
        if (!atk_backend::ModeMatchesDeviceSpec(mode, spec.c_str())) {
            std::cout << "设备串与所选模式不匹配（本地=atk，QUIC=quic=/host=，L2=l2=，VMCALL=transport=vmcall）。\n";
            continue;
        }
        std::string error;
        if (!atk_backend::SetDeviceSpec(spec.c_str(), &error)) {
            std::cout << error << "\n";
            continue;
        }
        return spec;
    }
}

const std::string* DeviceForMode(const backend_config::Values& values,
                                 atk_backend::Mode mode) {
    switch (mode) {
        case atk_backend::Mode::Local:
            return values.hasLocalDevice ? &values.localDevice : nullptr;
        case atk_backend::Mode::Quic:
            return values.hasQuicDevice ? &values.quicDevice : nullptr;
        case atk_backend::Mode::L2:
            return values.hasL2Device ? &values.l2Device : nullptr;
        case atk_backend::Mode::Vmcall:
            return values.hasVmcallDevice ? &values.vmcallDevice : nullptr;
    }
    return nullptr;
}

std::string* MutableDeviceForMode(backend_config::Values& values,
                                  atk_backend::Mode mode) {
    switch (mode) {
        case atk_backend::Mode::Local:
            values.hasLocalDevice = true;
            return &values.localDevice;
        case atk_backend::Mode::Quic:
            values.hasQuicDevice = true;
            return &values.quicDevice;
        case atk_backend::Mode::L2:
            values.hasL2Device = true;
            return &values.l2Device;
        case atk_backend::Mode::Vmcall:
            values.hasVmcallDevice = true;
            return &values.vmcallDevice;
    }
    return nullptr;
}

std::string SavedDeviceForMode(const backend_config::Values& values,
                               atk_backend::Mode mode) {
    if (const std::string* spec = DeviceForMode(values, mode)) {
        if (!spec->empty() &&
            atk_backend::ModeMatchesDeviceSpec(mode, spec->c_str())) {
            return *spec;
        }
    }
    if (values.hasAtkDevice &&
        atk_backend::ModeMatchesDeviceSpec(mode, values.atkDevice.c_str())) {
        return values.atkDevice;
    }
    return {};
}

bool ResolveSavedSelection(const backend_config::Values& values,
                           atk_backend::Mode& mode, std::string& spec) {
    // 新配置优先使用显式 Mode；缺少 Mode 时从设备串结构推断旧版配置。
    std::optional<atk_backend::Mode> selectedMode;
    if (values.hasMode) {
        atk_backend::Mode parsed{};
        if (ParseModeValue(values.mode, parsed)) selectedMode = parsed;
    }
    if (!selectedMode && values.hasAtkDevice) {
        atk_backend::Mode parsed{};
        if (atk_backend::ClassifyDeviceSpec(values.atkDevice.c_str(), &parsed)) {
            selectedMode = parsed;
        }
    }
    if (!selectedMode) return false;
    const std::string saved = SavedDeviceForMode(values, *selectedMode);
    if (saved.empty()) return false;
    mode = *selectedMode;
    spec = saved;
    return true;
}

bool EnsureL2NpcapEnvironment() {
    // L2 模式依赖 Npcap 的 wpcap.dll；缺失时在进入采集流程前完成安装检查。
    if (atk_backend::IsNpcapAvailable()) {
        return true;
    }
    std::printf("未检测到 Npcap 环境（wpcap.dll），正在自动下载并启动安装程序。\n"
                "如弹出 Npcap 安装向导，请按提示完成安装。\n");
    std::fflush(stdout);
    LOG_WARN("设备", "未检测到 Npcap 环境（wpcap.dll），正在自动下载并启动安装程序。");
    std::string error;
    if (!atk_backend::EnsureNpcap(&error)) {
        std::printf("Npcap 自动安装失败：%s\n", error.c_str());
        std::fflush(stdout);
        LOG_ERROR("设备", "Npcap 自动安装失败：%s", error.c_str());
        return false;
    }
    std::printf("Npcap 环境已就绪。\n");
    std::fflush(stdout);
    LOG_INFO("设备", "Npcap 环境检查通过。");
    return true;
}

bool ConnectAtk(const std::string& spec, std::string* error) {
    // 连接顺序有依赖：先加载动态库，再设置设备串并初始化 ATK 运行库，
    // 最后创建统一 VMM 句柄。任一步失败都保持未连接状态。
    if (!LoadLibraryW(L"leechcore.dll") || !LoadLibraryW(L"vmm.dll")) {
        if (error) {
            *error = "加载 leechcore.dll/vmm.dll 失败，Win32 error=" +
                     std::to_string(static_cast<unsigned long>(GetLastError()));
        }
        return false;
    }
    if (!atk_backend::SetDeviceSpec(spec.c_str(), error)) return false;
    if (!atk_backend::LoadRuntime(error)) return false;
    LOG_INFO("设备", "当前 ATK 设备串：%s", atk_backend::DeviceSpec().c_str());
    DmaData::vHandle = mem::DMA_Initialize();
    if (!DmaData::vHandle) {
        if (error) {
            *error = "ATK 设备连接失败，Win32 error=" +
                     std::to_string(static_cast<unsigned long>(GetLastError()));
        }
        return false;
    }
    atk_backend::Mode mode = atk_backend::Mode::Local;
    if (atk_backend::ClassifyDeviceSpec(spec.c_str(), &mode) &&
        mode == atk_backend::Mode::Vmcall) {
        std::string vmexit_error;
        if (!atk_vmexit::Probe(&vmexit_error)) {
            VMMDLL_Close(DmaData::vHandle);
            DmaData::vHandle = nullptr;
            if (error) {
                *error = "VMCALL/VMEXIT 直调通道验证失败：" + vmexit_error;
            }
            return false;
        }
        LOG_INFO("设备",
                 "VMCALL/VMEXIT 数据面自检成功（PING + GET_MEMMAP + READ_PHYS + READ_CHAIN）。");
    }
    return true;
}

bool SaveAtkSelection(const std::string& path, backend_config::Values& values,
                      atk_backend::Mode mode, const std::string& spec) {
    // 同时写入新旧字段，确保升级后仍能由旧版本或旧命令行别名读取。
    values.hasBackend = true;
    values.backend = "atk";
    values.hasMode = true;
    values.mode = atk_backend::ModeKey(mode);
    *MutableDeviceForMode(values, mode) = spec;
    values.hasAtkDevice = true;
    values.atkDevice = spec;
    std::string error;
    if (!backend_config::SaveFile(path, values, &error)) {
        LOG_WARN("设备", "保存连接配置失败：%s", error.c_str());
        return false;
    }
    LOG_INFO("设备", "已保存连接配置到 %s（%s / %s）", path.c_str(),
             atk_backend::ModeLabel(mode), spec.c_str());
    return true;
}
}  // namespace

int main(int argc,char** argv)
{
    // 关闭 stdout 缓冲，保证交互提示与日志在任意退出路径上都能立即显示。
    setvbuf(stdout, nullptr, _IONBF, 0);
    UseExecutableDirectoryAsWorkingDirectory();
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    bool terminal_color_available = true;
    for (const DWORD standard_handle : { STD_OUTPUT_HANDLE, STD_ERROR_HANDLE }) {
        const HANDLE handle = GetStdHandle(standard_handle);
        DWORD console_mode = 0;
        if (handle != INVALID_HANDLE_VALUE &&
            GetConsoleMode(handle, &console_mode)) {
            terminal_color_available =
                SetConsoleMode(handle, console_mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0 &&
                terminal_color_available;
        }
    }
    app_log::SetAutoColorSupported(terminal_color_available);
    auto logLevel=app_log::Level::Info;
    bool explicitLogLevel=false;
    bool probe=false;
    bool explicitBackend=false;
    std::optional<atk_backend::Mode> cliMode;
    bool explicitAtkDevice=false;
    std::string cliAtkDevice;
    std::string cliAtkDeviceError;
    // 第一阶段只解析命令行，不产生连接副作用；参数错误时直接返回用法。
    for (int i=1;i<argc;++i) {
        if (strcmp(argv[i],"--help")==0 || strcmp(argv[i],"-h")==0) { PrintUsage();return 0; }
        if (strcmp(argv[i],"--probe")==0) {probe=true;continue;}
        if (strcmp(argv[i],"--log-level")==0) {
            if (i+1>=argc || !app_log::ParseLevel(argv[++i], logLevel)) {
                LOG_ERROR("命令行", "参数 --log-level 的值无效；可选值：trace|debug|info|warn|error|fatal|off。");
                PrintUsage();return 2;
            }
            explicitLogLevel=true;
            continue;
        }
        if (strcmp(argv[i],"--backend")==0 && i+1<argc) {
            const std::string value = argv[++i];
            if (_stricmp(value.c_str(), "atk")==0 ||
                _stricmp(value.c_str(), "atkf1")==0) {
                cliMode.reset();
            } else {
                atk_backend::Mode mode{};
                if (!ParseModeValue(value, mode)) {
                    LOG_ERROR("命令行", "不支持的 --backend 值“%s”；当前仅支持 local|quic|l2|vmcall。",
                              value.c_str());
                    PrintUsage();return 2;
                }
                cliMode = mode;
            }
            explicitBackend=true;continue;
        }
        if (strcmp(argv[i],"--atk-device")==0 || strcmp(argv[i],"--atkf1-device")==0) {
            if (i+1>=argc) {
                LOG_ERROR("命令行", "参数 %s 缺少设备串。", argv[i]);
                PrintUsage();return 2;
            }
            cliAtkDevice = argv[++i];
            if (!atk_backend::IsAtkDeviceSpec(cliAtkDevice.c_str())) {
                atk_backend::SetDeviceSpec(cliAtkDevice.c_str(), &cliAtkDeviceError);
                LOG_ERROR("命令行", "设备串无效：%s", cliAtkDeviceError.c_str());
                PrintUsage();return 2;
            }
            explicitAtkDevice=true;
            continue;
        }
        LOG_ERROR("命令行", "未知参数：%s", argv[i]);
        PrintUsage();return 2;
    }
    if (explicitAtkDevice && cliMode) {
        if (!atk_backend::ModeMatchesDeviceSpec(*cliMode, cliAtkDevice.c_str())) {
            LOG_ERROR("命令行", "--atk-device 与 --backend 指定的模式不匹配。");
            return 2;
        }
    }
    if (!probe && !AcquireSingleInstance()) {
        LOG_INFO("启动", "检测到已有 AFG 实例，已唤出现有界面。");
        return 0;
    }

    // 优先使用当前目录的 Backend.ini，找不到时回退到可执行文件所在目录。
    std::string configPath = "Backend.ini";
    std::error_code ec;
    if (!std::filesystem::exists(configPath, ec)) {
        wchar_t exePath[MAX_PATH]{};
        if (GetModuleFileNameW(nullptr, exePath, MAX_PATH) > 0) {
            const auto candidate = std::filesystem::path(exePath).parent_path() / "Backend.ini";
            if (std::filesystem::exists(candidate, ec)) configPath = candidate.string();
        }
    }
    backend_config::Values configValues;
    bool configFound = false;
    std::string configError;
    if (!backend_config::LoadFile(configPath, configValues, configFound, &configError)) {
        LOG_ERROR("配置", "读取 %s 失败：%s", configPath.c_str(), configError.c_str());
        return 2;
    }
    if (configFound && configValues.hasBackend &&
        configValues.backend != "atk" && configValues.backend != "atkf1") {
        LOG_ERROR("配置", "%s 中的 Backend=“%s”不受支持；当前仅支持 ATK。",
                  configPath.c_str(), configValues.backend.c_str());
        return 2;
    }

    if (explicitLogLevel) app_log::SetLevel(logLevel);
    else app_log::LoadConfigLevel("Config.ini");
    // 后续所有采集都依赖高完整性级别与统一的 ATK 内存后端。
    ElevateToHigh();
    if (!mem::SelectBackend(mem::ReaderBackend::Atk)) return 1;
    mem::isCr3=false;mem::NewisCr3=false;

    std::array<bool, 4> needsInput{false, false, false, false};
    atk_backend::Mode activeMode = atk_backend::Mode::Local;
    std::string activeSpec;
    bool connected = false;

    // 某个模式连接失败后强制下次重新输入设备串，而不是反复尝试同一坏配置。
    auto markNeedsInput = [&](atk_backend::Mode mode) {
        needsInput[static_cast<std::size_t>(mode)] = true;
    };
    auto needsInputFor = [&](atk_backend::Mode mode) {
        return needsInput[static_cast<std::size_t>(mode)];
    };

    const auto finishConnect = [&](atk_backend::Mode mode, const std::string& spec,
                                   bool saveConfiguration) {
        // 连接成功后集中更新活动模式并按需持久化，避免各分支重复写状态。
        activeMode = mode;
        activeSpec = spec;
        connected = true;
        if (saveConfiguration && !probe) {
            SaveAtkSelection(configPath, configValues, mode, spec);
        }
        LOG_INFO("设备", "设备连接成功：%s。", atk_backend::ModeLabel(mode));
    };

    // 第二阶段按“显式设备串、显式模式、仅指定 ATK、交互选择”的顺序解析连接来源。
    if (explicitAtkDevice) {
        atk_backend::Mode mode{};
        atk_backend::ClassifyDeviceSpec(cliAtkDevice.c_str(), &mode);
        if (mode == atk_backend::Mode::L2 && !EnsureL2NpcapEnvironment()) {
            return 1;
        }
        std::string error;
        if (!ConnectAtk(cliAtkDevice, &error)) {
            LOG_FATAL("设备", "%s 连接失败：%s", atk_backend::ModeLabel(mode), error.c_str());
            return 1;
        }
        finishConnect(mode, cliAtkDevice, true);
    } else if (explicitBackend && cliMode) {
        const auto mode = *cliMode;
        if (mode == atk_backend::Mode::L2 && !EnsureL2NpcapEnvironment()) {
            return 1;
        }
        std::string spec = SavedDeviceForMode(configValues, mode);
        if (spec.empty()) {
            spec = PromptDeviceSpec(mode, {});
            if (spec.empty()) return 1;
        }
        std::string error;
        if (!ConnectAtk(spec, &error)) {
            LOG_FATAL("设备", "%s 连接失败：%s", atk_backend::ModeLabel(mode), error.c_str());
            return 1;
        }
        finishConnect(mode, spec, true);
    } else if (explicitBackend) {
        atk_backend::Mode mode = atk_backend::Mode::Local;
        std::string spec = "atk";
        if (!ResolveSavedSelection(configValues, mode, spec)) {
            mode = atk_backend::Mode::Local;
            spec = atk_backend::kDefaultDeviceSpec;
        }
        if (mode == atk_backend::Mode::L2 && !EnsureL2NpcapEnvironment()) {
            return 1;
        }
        std::string error;
        if (!ConnectAtk(spec, &error)) {
            LOG_FATAL("设备", "%s 连接失败：%s", atk_backend::ModeLabel(mode), error.c_str());
            return 1;
        }
        finishConnect(mode, spec, true);
    } else {
        atk_backend::Mode savedMode{};
        std::string savedSpec;
        if (ResolveSavedSelection(configValues, savedMode, savedSpec)) {
            std::string error;
            if (ConnectAtk(savedSpec, &error)) {
                LOG_INFO("设备", "使用已保存配置直接连接：%s", atk_backend::ModeLabel(savedMode));
                finishConnect(savedMode, savedSpec, false);
            } else {
                LOG_WARN("设备", "使用已保存配置连接失败：%s", error.c_str());
                markNeedsInput(savedMode);
            }
        }
        while (!connected) {
            atk_backend::Mode mode{};
            if (!PromptMode(mode)) {
                LOG_FATAL("设备", "未选择驱动模式，程序退出。");
                return 1;
            }
            if (mode == atk_backend::Mode::L2 && !EnsureL2NpcapEnvironment()) {
                std::cout << "Npcap 环境准备失败，返回驱动选择页面。\n";
                continue;
            }
            const std::string saved = SavedDeviceForMode(configValues, mode);
            std::string spec;
            if (!saved.empty() && !needsInputFor(mode)) {
                spec = saved;
            } else {
                spec = PromptDeviceSpec(mode, saved);
                if (spec.empty()) return 1;
            }
            std::string error;
            if (ConnectAtk(spec, &error)) {
                needsInput[static_cast<std::size_t>(mode)] = false;
                finishConnect(mode, spec, true);
                break;
            }
            LOG_ERROR("设备", "%s 连接失败：%s", atk_backend::ModeLabel(mode), error.c_str());
            markNeedsInput(mode);
            std::cout << "连接失败，返回驱动选择页面。\n";
        }
    }

    if (probe) {
        // 探针模式验证驱动链路、VMCALL 数据面和唯一 EventHub 共享视图。
        LOG_INFO("设备", "设备连接成功（探针模式）。");
        bool event_bus_ok = true;
        if (activeMode == atk_backend::Mode::Local ||
            activeMode == atk_backend::Mode::Vmcall) {
            atk_event_bus::Start();
            for (int attempt = 0; attempt < 50; ++attempt) {
                if (atk_event_bus::GetStatus().hub_active) break;
                Sleep(100);
            }
            const atk_event_bus::Status bus = atk_event_bus::GetStatus();
            event_bus_ok = bus.hub_active;
            if (event_bus_ok) {
                LOG_INFO("ATK事件", "EventHub 探针通过：%s", bus.state.c_str());
            } else {
                LOG_ERROR("ATK事件", "EventHub 探针失败：%s", bus.state.c_str());
            }
            atk_event_bus::Stop();
        }
        VMMDLL_Close(DmaData::vHandle);
        DmaData::vHandle = nullptr;
        return event_bus_ok ? 0 : 1;
    }
    (void)activeMode;
    (void)activeSpec;

    atk_event_bus::Start();
    EnableDebugPrivilege();
    DmaData::PID=mem::Get_Process_Id(Process);
    mem::Baseaddr=mem::Get_Moduleaddr(DmaData::vHandle,DmaData::PID,Process);
    // 等待目标进程和主模块出现；期间持续尝试 CR3 修复，使内存读取恢复可用。
    auto lastWaitLog=std::chrono::steady_clock::now()-std::chrono::seconds(5);
    while (!mem::Baseaddr || !DmaData::PID) {
        mem::RefreshConfigSetALL();
        const auto waitNow=std::chrono::steady_clock::now();
        if (waitNow-lastWaitLog>=std::chrono::seconds(5)) {
            LOG_INFO("启动", "等待游戏进程及模块基址就绪。");
            lastWaitLog=waitNow;
        }
        if (!mem::isCr3) {
            LOG_DEBUG("设备", "尝试修补 CR3。");
            if (mem::FixCr3()) LOG_INFO("设备", "CR3 修补成功，可以继续读取。");
        }
        DmaData::PID=mem::Get_Process_Id(Process);
        mem::Baseaddr=mem::Get_Moduleaddr(DmaData::vHandle,DmaData::PID,Process);
        Sleep(10);
    }
    if (key.InitKeyboard()) LOG_INFO("输入", "热键状态获取成功。");
    else LOG_WARN("输入", "热键状态获取失败，请尝试重启主机。");
    LOG_INFO("启动", "初始化完成，PID=%d 模块基址=0x%llX 日志级别=%s", DmaData::PID,
        static_cast<unsigned long long>(mem::Baseaddr), app_log::LevelName(app_log::GetLevel()));

    GameCamera.Initialize();
    px=GameCamera.ScreenSize.X/2;py=GameCamera.ScreenSize.Y/2;
    currentDir=std::filesystem::current_path();
    zdyfonts=listFontFiles(currentDir);
    // 建立相机链路的依赖：共享内存会话、统一观测运行时和唯一采集 Pipeline。
    // 目标地址提供器只读取旧采集层已发现的指针，真正的快照由 Pipeline 发布。
    afg::memory::atk::AtkMemorySession memory_session;
    afg::app::ObservationRuntime observation_runtime;
    if (!observation_runtime.start(mem::ReaderIdentity(), 0, 0) ||
        !afg::runtime::install_observation(observation_runtime)) {
        LOG_FATAL("观测", "统一观测数据面初始化失败。");
        atk_event_bus::Stop();
        return 1;
    }
    afg::acquisition::CameraPipeline camera_pipeline(
        memory_session,
        observation_runtime,
        [&observation_runtime]() { return observation_runtime.current_epoch(); },
        []() {
            return afg::acquisition::CameraReadTargets{
                GData::FCameraCacheEntry.load(std::memory_order_acquire),
                GData::MatrixPrt.load(std::memory_order_acquire),
                开关.已加密,
            };
        });
    RTModel::Init();
    RTModel::StartRayThread(); // [DIAG] temporarily disabled to measure read starvation
    g_exitRequested.store(false, std::memory_order_relaxed);
    // 第三阶段装配工作线程。相机路径已接入统一数据面，其余线程仍运行旧的
    // GData 采集/绘制/外发过渡链路；迁移完成后应逐步收窄这里的线程数量。
    // 旧路径采集线程：发现对象、批量读取并解密角色数据、采集死亡盒与物品，以及维护地图信息。
    std::thread A(GetData);
    std::thread B(ScatterData);
    // 相机采集线程：读取结果只发布到统一观测数据面，不再写入旧的相机共享字段。
    std::thread C([&camera_pipeline]() {
        camera_pipeline.run([]() {
            return g_exitRequested.load(std::memory_order_relaxed);
        });
    });
    // 旧路径采集线程：更新死亡盒、物品快照和当前地图信息。
    std::thread D(ScatterBoxData);
    std::thread E(UpMode);
    // 控制线程：消费目标与相机数据，执行自瞄和输入控制。
    std::thread F(AimThread);
    // 过渡桥接线程：读取旧 GData 快照并转换为雷达外发数据，不直接访问游戏内存。
    std::thread G(雷达线程);
    // 内存会话监测线程：跟踪 PML4/CR3 有效性，并在页表状态变化时刷新 TLB。
    std::thread H(CR3线程);
    atk_features::Start();
    ImGUI_Init(GameCamera.ScreenSize.X,GameCamera.ScreenSize.Y);

    // ImGUI_Init 在窗口关闭或 D3D 初始化失败时返回。先广播停止信号，
    // 再等待所有工作线程，防止可 join 的 std::thread 析构时触发 terminate()。
    g_exitRequested.store(true, std::memory_order_relaxed);
    auto joinWorker = [](std::thread& t) { if (t.joinable()) t.join(); };
    joinWorker(A);
    joinWorker(B);
    joinWorker(C);
    joinWorker(D);
    joinWorker(E);
    joinWorker(F);
    joinWorker(G);
    joinWorker(H);
    atk_features::Stop();
    // 所有工作线程退出后再销毁其共享依赖，最后卸下全局观测入口。
    position_capture::Shutdown();
    atk_event_bus::Stop();
    RTModel::StopRayThread();
    afg::runtime::clear_observation(observation_runtime);
    return 0;
}
