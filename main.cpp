#include <iostream>
#include <cstdio>
#include <string>
#include <windows.h>
#pragma comment(lib,"advapi32.lib")
#include "main.h"
#include "ImguiBase/imguibase.h"
#include "Memory/Mem.h"
#include "Function/Function.h"
#include "Read/Read.h"
#include "RTModel/RTModel.h"
#include "AimBot/AimBot.h"
#include "Function/Logger.h"
#include "Function/LoggerConfig.h"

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
    std::cout << "Usage: AFG-Cheat-SJZ.exe [--backend sjz|local|dma] (default: sjz) [--probe]\n"
                 "       [--log-level trace|debug|info|warn|error|fatal|off] (default: Config.ini, then info)\n"
                 "       AFG-Cheat-SJZ.exe --help\n";
}
int ReadChoice(const char* prompt,int fallback) {
    std::cout << prompt << std::flush;
    char input[64]{};
    if (!fgets(input,sizeof(input),stdin)) return fallback;
    const auto newline=strchr(input,'\n');
    if (!newline) { int next;while ((next=getchar())!='\n' && next!=EOF) {} }
    input[strcspn(input,"\r\n")]=0;
    if (strcmp(input,"1")==0) return 1;
    if (strcmp(input,"2")==0) return 2;
    if (strcmp(input,"3")==0) return 3;
    return fallback;
}
}

int main(int argc,char** argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    auto backend=mem::ReaderBackend::SjzCoord;
    auto logLevel=app_log::Level::Info;
    bool explicitLogLevel=false;
    bool explicitBackend=false,probe=false;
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
            const auto value=argv[++i];
            if (strcmp(value,"dma")==0) backend=mem::ReaderBackend::Dma;
            else if (strcmp(value,"local")==0) backend=mem::ReaderBackend::IntelLocal;
            else if (strcmp(value,"sjz")==0) backend=mem::ReaderBackend::SjzCoord;
            else { PrintUsage();return 2; }
            explicitBackend=true;continue;
        }
        PrintUsage();return 2;
    }
    if (explicitLogLevel) app_log::SetLevel(logLevel);
    else app_log::LoadConfigLevel("Config.ini");
    ElevateToHigh();
    if (!explicitBackend) {
        const int choice=ReadChoice("请选择读取方式:\n 1. DMA\n 2. 本地 Intel vt_hook 驱动\n 3. 本地 SJZCoord 驱动（解密1203，默认）\n> ",3);
        backend = choice==2 ? mem::ReaderBackend::IntelLocal :
                   choice==3 ? mem::ReaderBackend::SjzCoord : mem::ReaderBackend::Dma;
    }
    if (!mem::SelectBackend(backend)) return 1;
    if (mem::IsLocal()) {
        mem::isCr3=false;mem::NewisCr3=false;
        if (!mem::InitializeLocal()) {
            const char* tag=mem::UseSjzCoord() ? "SjzCoord" : "IntelLocal";
            LOG_FATAL(tag, "设备连接失败，Win32 error=%lu。请检查本地读取驱动已安装并启动、当前进程具有设备访问权限。", mem::LocalError());
            return 1;
        }
        LOG_INFO(mem::UseSjzCoord() ? "SjzCoord" : "IntelLocal", "本地读取设备及协议检查通过。");
        if (probe) {mem::CloseLocal();return 0;}
    } else {
        // DMA DLLs are delay-loaded so local mode starts without this stack.
        // Load explicitly here to report missing dependencies before first call.
        if (!LoadLibraryW(L"leechcore.dll") || !LoadLibraryW(L"vmm.dll")) {
            LOG_FATAL("DMA", "加载 leechcore.dll/vmm.dll 失败，Win32 error=%lu", GetLastError());
            return 1;
        }
        mem::isCr3=ReadChoice("请选择是否需要处理动态CR3:\n 1.需要\n 2.不需要（默认）\n> ",2)==1;
        if (mem::isCr3)
            mem::NewisCr3=ReadChoice("请选择CR3类型:\n 1.变种Cr3\n 2.正常Cr3（默认）\n> ",2)==1;
        DmaData::vHandle=mem::DMA_Initialize();
        if (probe) {
            if (!DmaData::vHandle) {LOG_FATAL("DMA", "设备连接失败。");return 1;}
            LOG_INFO("DMA", "设备连接成功。");
            VMMDLL_Close(DmaData::vHandle);DmaData::vHandle=nullptr;return 0;
        }
        while (!DmaData::vHandle) {
            LOG_WARN("DMA", "设备连接失败，2 秒后重试。");
            Sleep(2000);DmaData::vHandle=mem::DMA_Initialize();
        }
        LOG_INFO("DMA", "设备连接成功。");
    }

    EnableDebugPrivilege();
    DmaData::PID=mem::Get_Process_Id(Process);
    mem::Baseaddr=mem::Get_Moduleaddr(DmaData::vHandle,DmaData::PID,Process);
    auto lastWaitLog=std::chrono::steady_clock::now()-std::chrono::seconds(5);
    while (!mem::Baseaddr || !DmaData::PID) {
        const char* tag = mem::UseSjzCoord() ? "SjzCoord" : "IntelLocal";
        if (mem::IsLocal() && !mem::LocalDeviceReady()) {
            LOG_FATAL(tag, "设备会话已断开，Win32 error=%lu", mem::LocalError());
            mem::CloseLocal();return 1;
        }
        if (mem::IsLocal() && DmaData::PID && mem::LocalError()==ERROR_ACCESS_DENIED) {
            LOG_FATAL(tag, "目标进程读取访问失败，Win32 error=5。");
            mem::CloseLocal();return 1;
        }
        mem::RefreshConfigSetALL();
        const auto waitNow=std::chrono::steady_clock::now();
        if (waitNow-lastWaitLog>=std::chrono::seconds(5)) {
            LOG_INFO("Startup", "等待游戏进程及模块基址就绪。");
            lastWaitLog=waitNow;
        }
        if (!mem::IsLocal() && !mem::isCr3) {
            LOG_DEBUG("DMA", "尝试修补 CR3。");
            if (mem::FixCr3()) LOG_INFO("DMA", "CR3 修补成功，可继续读取。");
        }
        DmaData::PID=mem::Get_Process_Id(Process);
        mem::Baseaddr=mem::Get_Moduleaddr(DmaData::vHandle,DmaData::PID,Process);
        Sleep(mem::IsLocal() ? 1000 : 10);
    }
    if (key.InitKeyboard()) LOG_INFO("Input", "热键状态获取成功。");
    else LOG_WARN("Input", "热键状态获取失败，请尝试重启主机。");
    LOG_INFO("Startup", "初始化完成，PID=%d 模块=0x%llX 日志级别=%s", DmaData::PID,
        static_cast<unsigned long long>(mem::Baseaddr), app_log::LevelName(app_log::GetLevel()));

    GameCamera.Initialize();
    px=GameCamera.ScreenSize.X/2;py=GameCamera.ScreenSize.Y/2;
    currentDir=std::filesystem::current_path();
    zdyfonts=listFontFiles(currentDir);
    RTModel::Init();
    RTModel::StartRayThread(); // [DIAG] temporarily disabled to measure read starvation
    g_exitRequested.store(false, std::memory_order_relaxed);
    std::thread A(GetData);
    std::thread B(ScatterData);
    std::thread C(ScatterCamera);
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
    RTModel::StopRayThread();
    return 0;
}
