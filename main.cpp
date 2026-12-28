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
#include "Read/CoordCapture.h"
#include "RTModel/RTModel.h"
#include "AimBot/AimBot.h"
#include "Function/Logger.h"
#include "Function/LoggerConfig.h"
#include "Acquisition/Pipelines/CameraPipeline.h"
#include "App/ObservationAccess.h"
#include "App/ObservationRuntime.h"
#include "Platform/Memory/Atk/AtkMemorySession.h"

// ---- Little Code Sauce: 启动即提权到 High（读 ACE 保护进程必需）----
#include <sddl.h>
#pragma comment(lib,"advapi32.lib")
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
    if(ok){ LOG_INFO("Elevate", "已提权到 High 完整性"); }
    else { LOG_WARN("Elevate", "提权 High 失败 err=%lu（需以管理员启动）", e); }
    return ok;
}
static const char* Process = "DeltaForceClient-Win64-Shipping.exe";
std::filesystem::path currentDir;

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
void PrintUsage() {
    std::cout << "Usage: AFG-Cheat-SJZ.exe [--backend atk|local|quic|l2] [--atk-device <spec>] [--probe]\n"
                 "       ATK modes:\n"
                 "         local : named pipe \\\\.\\pipe\\ATK_Control_v1          (device spec: atk)\n"
                 "         quic  : remote ATKd.exe                       (spec: atk://quic=HOST:PORT[,...])\n"
                 "         l2    : Ethernet / Npcap                      (spec: atk://l2=<auto|MAC>,backend=npcap[,...])\n"
                 "       Optional Backend.ini: AtkMode=local|quic|l2, AtkLocal=, AtkQuic=, AtkL2=, AtkDevice=\n"
                 "       legacy aliases: --backend atkf1, --atkf1-device, Backend=atkf1, Atkf1Device=\n"
                 "       [--log-level trace|debug|info|warn|error|fatal|off] (default: Config.ini, then info)\n"
                 "       AFG-Cheat-SJZ.exe --help\n";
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
    return false;
}

bool PromptMode(atk_backend::Mode& mode) {
    while (true) {
        std::cout << "请选择 ATK 驱动模式:\n"
                     " 1. ATK 本地模式 (命名管道 \\\\.\\pipe\\ATK_Control_v1)\n"
                     " 2. ATK QUIC 模式 (远程 ATKd.exe)\n"
                     " 3. ATK L2 模式 (以太网 / Npcap)\n"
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
        if (ParseModeValue(line, mode)) return true;
        std::cout << "无效选择，请输入 1/2/3。\n";
    }
}

bool LooksLikeAtkSpec(const std::string& line) {
    if (line == "atk") return true;
    if (line.size() <= 3u || _strnicmp(line.c_str(), "atk", 3u) != 0) return false;
    return line[3] == ':' || line[3] == '/';
}

std::string PromptDeviceSpec(atk_backend::Mode mode, const std::string& saved) {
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
            std::cout << "设备串与所选模式不匹配（本地=atk，QUIC=quic=/host=，L2=l2=）。\n";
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
    if (atk_backend::IsNpcapAvailable()) {
        return true;
    }
    std::cout << "未检测到 Npcap 环境（wpcap.dll），正在自动下载并启动 Npcap 安装程序...\n"
                 "如弹出 Npcap 安装向导，请按提示完成安装。\n" << std::flush;
    LOG_WARN("ATK", "未检测到 Npcap，开始自动安装。");
    std::string error;
    if (!atk_backend::EnsureNpcap(&error)) {
        std::cout << "Npcap 自动安装失败：" << error << "\n";
        LOG_ERROR("ATK", "Npcap 自动安装失败：%s", error.c_str());
        return false;
    }
    std::cout << "Npcap 环境已就绪。\n";
    LOG_INFO("ATK", "Npcap 环境检查通过。");
    return true;
}

bool ConnectAtk(const std::string& spec, std::string* error) {
    if (!LoadLibraryW(L"leechcore.dll") || !LoadLibraryW(L"vmm.dll")) {
        if (error) {
            *error = "加载 leechcore.dll/vmm.dll 失败，Win32 error=" +
                     std::to_string(static_cast<unsigned long>(GetLastError()));
        }
        return false;
    }
    if (!atk_backend::SetDeviceSpec(spec.c_str(), error)) return false;
    if (!atk_backend::LoadRuntime(error)) return false;
    LOG_INFO("ATK", "ATK device spec: %s", atk_backend::DeviceSpec().c_str());
    DmaData::vHandle = mem::DMA_Initialize();
    if (!DmaData::vHandle) {
        if (error) {
            *error = "ATK 设备连接失败，Win32 error=" +
                     std::to_string(static_cast<unsigned long>(GetLastError()));
        }
        return false;
    }
    return true;
}

bool SaveAtkSelection(const std::string& path, backend_config::Values& values,
                      atk_backend::Mode mode, const std::string& spec) {
    values.hasBackend = true;
    values.backend = "atk";
    values.hasMode = true;
    values.mode = atk_backend::ModeKey(mode);
    *MutableDeviceForMode(values, mode) = spec;
    values.hasAtkDevice = true;
    values.atkDevice = spec;
    std::string error;
    if (!backend_config::SaveFile(path, values, &error)) {
        LOG_WARN("ATK", "保存配置失败: %s", error.c_str());
        return false;
    }
    LOG_INFO("ATK", "已保存连接配置到 %s（%s / %s）", path.c_str(),
             atk_backend::ModeLabel(mode), spec.c_str());
    return true;
}
}  // namespace

int main(int argc,char** argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    SetConsoleOutputCP(GetACP());
    SetConsoleCP(GetACP());
    auto logLevel=app_log::Level::Info;
    bool explicitLogLevel=false;
    bool probe=false;
    bool explicitBackend=false;
    std::optional<atk_backend::Mode> cliMode;
    bool explicitAtkDevice=false;
    std::string cliAtkDevice;
    std::string cliAtkDeviceError;
    for (int i=1;i<argc;++i) {
        if (strcmp(argv[i],"--help")==0 || strcmp(argv[i],"-h")==0) { PrintUsage();return 0; }
        if (strcmp(argv[i],"--probe")==0) {probe=true;continue;}
        if (strcmp(argv[i],"--log-level")==0) {
            if (i+1>=argc || !app_log::ParseLevel(argv[++i], logLevel)) {
                std::cerr << "Invalid --log-level; expected trace|debug|info|warn|error|fatal|off.\n";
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
                    std::cerr << "Unsupported --backend '" << value
                              << "' (only ATK modes local|quic|l2 are supported)\n";
                    PrintUsage();return 2;
                }
                cliMode = mode;
            }
            explicitBackend=true;continue;
        }
        if (strcmp(argv[i],"--atk-device")==0 || strcmp(argv[i],"--atkf1-device")==0) {
            if (i+1>=argc) { PrintUsage();return 2; }
            cliAtkDevice = argv[++i];
            if (!atk_backend::IsAtkDeviceSpec(cliAtkDevice.c_str())) {
                atk_backend::SetDeviceSpec(cliAtkDevice.c_str(), &cliAtkDeviceError);
                std::cerr << cliAtkDeviceError << "\n";
                PrintUsage();return 2;
            }
            explicitAtkDevice=true;
            continue;
        }
        PrintUsage();return 2;
    }
    if (explicitAtkDevice && cliMode) {
        if (!atk_backend::ModeMatchesDeviceSpec(*cliMode, cliAtkDevice.c_str())) {
            std::cerr << "--atk-device does not match --backend mode\n";
            return 2;
        }
    }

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
        std::cerr << configError << "\n";
        return 2;
    }
    if (configFound && configValues.hasBackend &&
        configValues.backend != "atk" && configValues.backend != "atkf1") {
        std::cerr << configPath << ": unsupported Backend '" << configValues.backend
                  << "' (only ATK modes are supported)\n";
        return 2;
    }

    if (explicitLogLevel) app_log::SetLevel(logLevel);
    else app_log::LoadConfigLevel("Config.ini");
    ElevateToHigh();
    if (!mem::SelectBackend(mem::ReaderBackend::Atk)) return 1;
    mem::isCr3=false;mem::NewisCr3=false;

    std::array<bool, 3> needsInput{false, false, false};
    atk_backend::Mode activeMode = atk_backend::Mode::Local;
    std::string activeSpec;
    bool connected = false;

    auto markNeedsInput = [&](atk_backend::Mode mode) {
        needsInput[static_cast<std::size_t>(mode)] = true;
    };
    auto needsInputFor = [&](atk_backend::Mode mode) {
        return needsInput[static_cast<std::size_t>(mode)];
    };

    const auto finishConnect = [&](atk_backend::Mode mode, const std::string& spec,
                                   bool saveConfiguration) {
        activeMode = mode;
        activeSpec = spec;
        connected = true;
        if (saveConfiguration && !probe) {
            SaveAtkSelection(configPath, configValues, mode, spec);
        }
        LOG_INFO("ATK", "%s 设备连接成功。", atk_backend::ModeLabel(mode));
    };

    if (explicitAtkDevice) {
        atk_backend::Mode mode{};
        atk_backend::ClassifyDeviceSpec(cliAtkDevice.c_str(), &mode);
        if (mode == atk_backend::Mode::L2 && !EnsureL2NpcapEnvironment()) {
            return 1;
        }
        std::string error;
        if (!ConnectAtk(cliAtkDevice, &error)) {
            LOG_FATAL("ATK", "%s 连接失败：%s", atk_backend::ModeLabel(mode), error.c_str());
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
            LOG_FATAL("ATK", "%s 连接失败：%s", atk_backend::ModeLabel(mode), error.c_str());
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
            LOG_FATAL("ATK", "%s 连接失败：%s", atk_backend::ModeLabel(mode), error.c_str());
            return 1;
        }
        finishConnect(mode, spec, true);
    } else {
        atk_backend::Mode savedMode{};
        std::string savedSpec;
        if (ResolveSavedSelection(configValues, savedMode, savedSpec)) {
            std::string error;
            if (ConnectAtk(savedSpec, &error)) {
                LOG_INFO("ATK", "使用已保存配置直接连接：%s", atk_backend::ModeLabel(savedMode));
                finishConnect(savedMode, savedSpec, false);
            } else {
                LOG_WARN("ATK", "已保存配置连接失败：%s", error.c_str());
                markNeedsInput(savedMode);
            }
        }
        while (!connected) {
            atk_backend::Mode mode{};
            if (!PromptMode(mode)) {
                LOG_FATAL("ATK", "未选择驱动模式，退出。");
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
            LOG_ERROR("ATK", "%s 连接失败：%s", atk_backend::ModeLabel(mode), error.c_str());
            markNeedsInput(mode);
            std::cout << "连接失败，返回驱动选择页面。\n";
        }
    }

    if (probe) {
        LOG_INFO("ATK", "设备连接成功。");
        VMMDLL_Close(DmaData::vHandle);
        DmaData::vHandle = nullptr;
        return 0;
    }
    (void)activeMode;
    (void)activeSpec;

    EnableDebugPrivilege();
    DmaData::PID=mem::Get_Process_Id(Process);
    mem::Baseaddr=mem::Get_Moduleaddr(DmaData::vHandle,DmaData::PID,Process);
    auto lastWaitLog=std::chrono::steady_clock::now()-std::chrono::seconds(5);
    while (!mem::Baseaddr || !DmaData::PID) {
        mem::RefreshConfigSetALL();
        const auto waitNow=std::chrono::steady_clock::now();
        if (waitNow-lastWaitLog>=std::chrono::seconds(5)) {
            LOG_INFO("Startup", "等待游戏进程及模块基址就绪。");
            lastWaitLog=waitNow;
        }
        if (!mem::isCr3) {
            LOG_DEBUG("ATK", "尝试修补 CR3。");
            if (mem::FixCr3()) LOG_INFO("ATK", "CR3 修补成功，可继续读取。");
        }
        DmaData::PID=mem::Get_Process_Id(Process);
        mem::Baseaddr=mem::Get_Moduleaddr(DmaData::vHandle,DmaData::PID,Process);
        Sleep(10);
    }
    if (key.InitKeyboard()) LOG_INFO("Input", "热键状态获取成功。");
    else LOG_WARN("Input", "热键状态获取失败，请尝试重启主机。");
    LOG_INFO("Startup", "初始化完成，PID=%d 模块=0x%llX 日志级别=%s", DmaData::PID,
        static_cast<unsigned long long>(mem::Baseaddr), app_log::LevelName(app_log::GetLevel()));

    GameCamera.Initialize();
    px=GameCamera.ScreenSize.X/2;py=GameCamera.ScreenSize.Y/2;
    currentDir=std::filesystem::current_path();
    zdyfonts=listFontFiles(currentDir);
    afg::memory::atk::AtkMemorySession memory_session;
    afg::app::ObservationRuntime observation_runtime;
    if (!observation_runtime.start(mem::ReaderIdentity(), 0, 0) ||
        !afg::runtime::install_observation(observation_runtime)) {
        LOG_FATAL("Observation", "统一观测数据面初始化失败。");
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
    std::thread A(GetData);
    std::thread B(ScatterData);
    std::thread C([&camera_pipeline]() {
        camera_pipeline.run([]() {
            return g_exitRequested.load(std::memory_order_relaxed);
        });
    });
    std::thread D(ScatterBoxData);
    std::thread E(UpMode);
    std::thread F(AimThread);
    std::thread G(雷达线程);
    std::thread H(CR3线程);
    ImGUI_Init(GameCamera.ScreenSize.X,GameCamera.ScreenSize.Y);

    // ImGUI_Init returned (window closed or D3D init failed): stop and join all
    // workers so no joinable std::thread is destroyed (which would terminate()).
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
    coord_capture::Shutdown();
    RTModel::StopRayThread();
    afg::runtime::clear_observation(observation_runtime);
    return 0;
}
