#include"Mem.h"
#include "AtkBackend.h"
#include "AtkChain.h"
#include "ExactReader.hpp"
#include "MemBatchRead.h"
#include "../Function/Logger.h"
#include "../Platform/Atk/AtkEventBus.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <limits>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <thread>
#include <vector>

// 旧读取层实现：在 VMM/ATK 之上提供批量读取、scatter、模块地址和键鼠状态等兼容接口。
using namespace std;
int win_logon_pid = 0;
uint64_t win32kbase = 0;
uint64_t gafAsyncKeyStateExport = 0;
uint8_t state_bitmap[64]{ };
uint8_t previous_state_bitmap[256 / 8]{ };
bool 主机鼠标控制中 = false;
std::shared_mutex mutexDec;

namespace {
thread_local mem::ReadIoStats g_threadReadIoStats;
thread_local uint64_t g_pendingScatterItems = 0;
thread_local uint64_t g_pendingScatterBytes = 0;
std::atomic<uint64_t> g_globalReadBatches{ 0 };
std::atomic<uint64_t> g_globalReadItems{ 0 };
std::atomic<uint64_t> g_globalReadBytes{ 0 };

void AddGlobalReadIo(uint64_t items, uint64_t bytes) {
    g_globalReadBatches.fetch_add(1u, std::memory_order_relaxed);
    g_globalReadItems.fetch_add(items, std::memory_order_relaxed);
    g_globalReadBytes.fetch_add(bytes, std::memory_order_relaxed);
}

struct ScatterEntry {
    uint64_t address = 0u;
    uint32_t size = 0u;
    std::vector<uint8_t> data;
    bool ok = false;
};

struct ScatterHandleState {
    std::mutex mutex;
    VMMDLL_SCATTER_HANDLE native = nullptr;
    std::vector<ScatterEntry> entries;
};

ScatterHandleState* AsScatterState(VMMDLL_SCATTER_HANDLE handle) {
    return static_cast<ScatterHandleState*>(handle);
}

bool EnsureNativeScatterLocked(ScatterHandleState& state) {
    if (state.native) return true;
    if (!DmaData::vHandle || !DmaData::PID) return false;
    state.native = VMMDLL_Scatter_Initialize(
        DmaData::vHandle, DmaData::PID,
        VMMDLL_FLAG_NOCACHE | VMMDLL_FLAG_ZEROPAD_ON_FAIL);
    return state.native != nullptr;
}
}  // namespace

mem::ReadIoStats mem::ThreadReadIoStats() {
    return g_threadReadIoStats;
}

mem::ReadIoStats mem::GlobalReadIoStats() {
    return ReadIoStats{
        g_globalReadBatches.load(std::memory_order_relaxed),
        g_globalReadItems.load(std::memory_order_relaxed),
        g_globalReadBytes.load(std::memory_order_relaxed),
    };
}

void mem::ResetThreadReadIoStats() {
    g_threadReadIoStats = {};
    g_pendingScatterItems = 0;
    g_pendingScatterBytes = 0;
}

void mem::ResetGlobalReadIoStats() {
    g_globalReadBatches.store(0u, std::memory_order_relaxed);
    g_globalReadItems.store(0u, std::memory_order_relaxed);
    g_globalReadBytes.store(0u, std::memory_order_relaxed);
}

void mem::NoteSingleRead(size_t bytes) {
    NoteBatchRead(1u, static_cast<uint64_t>(bytes));
}

void mem::NoteBatchRead(uint64_t items, uint64_t bytes) {
    ++g_threadReadIoStats.batches;
    g_threadReadIoStats.items += items;
    g_threadReadIoStats.bytes += bytes;
    AddGlobalReadIo(items, bytes);
}

//初始化DMA
VMM_HANDLE mem::DMA_Initialize()
{
    const auto owned = atk_backend::BuildVmmArgs();
    vector<LPCSTR> args;
    args.reserve(owned.size());
    for (const auto& arg : owned) args.push_back(arg.c_str());
    return VMMDLL_Initialize(static_cast<DWORD>(args.size()), args.data());
}

unsigned char abort2[4] = { 0x10, 0x00, 0x10, 0x00 };
bool mem::SetFPGA()
{
    if (IsLocal()) return false;
    if (UseAtk()) return true;
    ULONG64 qwID = 0, qwVersionMajor = 0, qwVersionMinor = 0;
    if (!VMMDLL_ConfigGet(DmaData::vHandle, LC_OPT_FPGA_FPGA_ID, &qwID) ||
        !VMMDLL_ConfigGet(DmaData::vHandle, LC_OPT_FPGA_VERSION_MAJOR, &qwVersionMajor) ||
        !VMMDLL_ConfigGet(DmaData::vHandle, LC_OPT_FPGA_VERSION_MINOR, &qwVersionMinor))
    {
        return false;
    }

    if ((qwVersionMajor >= 4) && ((qwVersionMajor >= 5) || (qwVersionMinor >= 7)))
    {
        HANDLE handle;
        LC_CONFIG config;

        // 使用传统的成员赋值和 strncpy 复制字符串
        config.dwVersion = LC_CONFIG_VERSION;
        strncpy(config.szDevice, "existing", sizeof(config.szDevice) - 1);  // 确保不会溢出
        config.szDevice[sizeof(config.szDevice) - 1] = '\0';  // 确保字符串结尾是'\0'

        handle = LcCreate(&config);
        if (!handle)
        {
            return false;
        }

        LcCommand(handle, LC_CMD_FPGA_CFGREGPCIE_MARKWR | 0x002, 4, reinterpret_cast<PBYTE>(&abort2), NULL, NULL);
        LcClose(handle);
    }

    return true;
}

bool mem::DMA_Init() {
    if (IsLocal()) return false;

    vector<LPCSTR> args = { "-norefresh", "-device", "fpga://algo=0" };
    vector<string> atkArgs;
    if (UseAtk()) {
        atkArgs = atk_backend::BuildVmmArgs();
        args.clear();
        for (const auto& arg : atkArgs) args.push_back(arg.c_str());
    }

    DmaData::vHandle = VMMDLL_Initialize(args.size(), args.data());
    if (!DmaData::vHandle)
    {
        return false;
    }
    if (UseAtk()) {
        return true;
    }

    ULONG64 FPGA_ID = 0, DEVICE_ID = 0;

    VMMDLL_ConfigGet(DmaData::vHandle, LC_OPT_FPGA_FPGA_ID, &FPGA_ID);
    VMMDLL_ConfigGet(DmaData::vHandle, LC_OPT_FPGA_DEVICE_ID, &DEVICE_ID);
    if (!mem::SetFPGA())
    {
        LOG_ERROR("内存", "无法设置 FPGA 工作模式。");
        VMMDLL_Close(DmaData::vHandle);
        DmaData::vHandle = nullptr;
        return false;
    }
    return true;
}

//DMA获取进程ID
int mem::Get_Process_Id(const char* process_name)
{
    DWORD buffer;
    if (VMMDLL_PidGetFromName(DmaData::vHandle, (LPSTR)process_name, &buffer))
        return buffer;
    return 0;
}

bool mem::Read(uintptr_t address, void* buffer, size_t size)
{
    if (!buffer || size == 0) return false;
    const auto handle = DmaData::vHandle;
    const auto pid = DmaData::PID;
    const bool physicalMode = isCr3;
    if (!handle || !pid) return false;
    if (atk_chain::DirectVmExitEnabled()) {
        std::memset(buffer, 0, size);
        if (!physicalMode) {
            return atk_chain::ReadVirtual(address, buffer, size);
        }
        return exact_memory::Read(
            address, buffer, size, true,
            [](uint64_t, void*, size_t) { return false; },
            [](uint64_t at, uint64_t& physical) {
                return atk_chain::TranslateVirtual(at, &physical);
            },
            [](uint64_t at, void* out, size_t bytes) {
                return atk_chain::ReadPhysical(at, out, bytes);
            });
    }
    NoteSingleRead(size);
    const auto sameSession = [=]() {
        return handle == DmaData::vHandle && pid == DmaData::PID && physicalMode == isCr3;
    };
    const auto readComplete = [=](DWORD targetPid, uint64_t at, void* out, size_t bytes) {
        DWORD read_size = 0;
        return sameSession() && VMMDLL_MemReadEx(handle, targetPid, at,
            static_cast<PBYTE>(out), static_cast<DWORD>(bytes), &read_size,
            VMMDLL_FLAG_NOCACHE) && read_size == bytes && sameSession();
    };
    return exact_memory::Read(address, buffer, size, physicalMode,
        [=](uint64_t at, void* out, size_t bytes) { return readComplete(pid, at, out, bytes); },
        [=](uint64_t at, uint64_t& physical) {
            return sameSession() && VMMDLL_MemVirt2Phys(handle, pid, at, &physical) && sameSession();
        },
        [=](uint64_t at, void* out, size_t bytes) { return readComplete(DWORD(-1), at, out, bytes); });
}

bool mem::ReadPhysical(uint64_t address, void* buffer, size_t size)
{
    if (!buffer || !size) return false;
    if (atk_chain::DirectVmExitEnabled()) {
        return atk_chain::ReadPhysical(address, buffer, size);
    }
    if (size > UINT32_MAX) return false;
    if (!DmaData::vHandle) return false;
    NoteSingleRead(size);
    DWORD bytesRead = 0u;
    return VMMDLL_MemReadEx(
               DmaData::vHandle, DWORD(-1), address,
               static_cast<PBYTE>(buffer), static_cast<DWORD>(size),
               &bytesRead, VMMDLL_FLAG_NOCACHE) != FALSE &&
           bytesRead == size;
}

bool mem::ReadVirtualForPid(int pid, uint64_t address, void* buffer,
                            size_t size)
{
    if (!buffer || !size || pid == 0) return false;
    if (atk_chain::DirectVmExitEnabled()) {
        if (pid == -1) return atk_chain::ReadPhysical(address, buffer, size);
        const int cleanPid = pid & ~static_cast<int>(
            VMMDLL_PID_PROCESS_WITH_KERNELMEMORY);
        return cleanPid > 0 &&
               atk_chain::ReadVirtualForPid(
                   static_cast<std::uint32_t>(cleanPid),
                   address, buffer, size);
    }
    if (size > UINT32_MAX) return false;
    if (!DmaData::vHandle) return false;
    NoteSingleRead(size);
    DWORD bytesRead = 0u;
    return VMMDLL_MemReadEx(
               DmaData::vHandle, pid, address,
               static_cast<PBYTE>(buffer), static_cast<DWORD>(size),
               &bytesRead, VMMDLL_FLAG_NOCACHE) != FALSE &&
           bytesRead == size;
}


//DMA获取模块基址
uint64_t mem::Get_Moduleaddr(VMM_HANDLE Hvmm, int PID, const char* module_name)
{
    return VMMDLL_ProcessGetModuleBaseU(Hvmm, PID, (LPSTR)module_name);
}


std::string c_registry::QueryValue(const char* path, e_registry_type type)
{
    if (!DmaData::vHandle)
        return "";

    BYTE buffer[0x128];
    DWORD _type = static_cast<DWORD>(type);
    DWORD size = sizeof(buffer);

    if (!VMMDLL_WinReg_QueryValueExU(DmaData::vHandle, const_cast<LPSTR>(path), &_type, buffer, &size))
    {
        LOG_WARN("注册表", "读取注册表值失败：%s", path);
        return "";
    }
    //TODO: implement something nicer & better than this.
    if (type == e_registry_type::dword)
    {
        DWORD dwordValue = *reinterpret_cast<DWORD*>(buffer);
        return std::to_string(dwordValue);
    }
    std::wstring wstr = std::wstring(reinterpret_cast<wchar_t*>(buffer));
    return std::string(wstr.begin(), wstr.end());
}

uint64_t cbSize = 0x80000;
//callback for VfsFileListU
VOID cbAddFile(_Inout_ HANDLE h, _In_ LPCSTR uszName, _In_ ULONG64 cb, _In_opt_ PVMMDLL_VFS_FILELIST_EXINFO pExInfo)
{
    if (strcmp(uszName, "dtb.txt") == 0)
        cbSize = cb;
}

struct Info
{
    uint32_t index;
    uint32_t process_id;
    uint64_t dtb;
    uint64_t kernelAddr;
    std::string name;
};


std::string process_name = "DeltaForceClient-Win64-Shipping.exe";
bool mem::FixCr32()
{
    if (IsLocal()) return false;
    PVMMDLL_MAP_MODULEENTRY module_entry = NULL;
    PVMMDLL_MAP_PFN pfnMap;
    DWORD progress = 0;             // 进度
    BOOL resultA = VMMDLL_Map_GetPfnEx(DmaData::vHandle, &pfnMap, true, &progress);
    bool found = false;
    if (resultA)
    {
        for (int i = 0; i < pfnMap->cMap; i++)
        {
            if (pfnMap->pMap[i].AddressInfo.dwPid == 0)
            {
                uint64_t dtb_full = (uint64_t)pfnMap->pMap[i].dwPfn << 12; // 左移 12 位，补全高位
                VMMDLL_ConfigSet(DmaData::vHandle, VMMDLL_OPT_PROCESS_DTB | DmaData::PID, dtb_full);
                auto result = VMMDLL_Map_GetModuleFromNameU(DmaData::vHandle, DmaData::PID, const_cast<LPSTR>(process_name.c_str()), &module_entry, NULL);
                if (result)
                {
                    MemIO::Clear();
                    MemIO::SetProcessId(DmaData::PID, dtb_full);
                    LOG_DEBUG("内存", "页表基址（DTB）=0x%llX", static_cast<unsigned long long>(dtb_full));
                    found = true;
                    break;
                }
            }

        }
        VMMDLL_MemFree(pfnMap);
    }


    return found;
}

bool mem::FixCr3()
{
    if (IsLocal()) return false;
    PVMMDLL_MAP_MODULEENTRY module_entry = NULL;
    bool result;// = VMMDLL_Map_GetModuleFromNameU(DmaData::vmm_handle, DmaData::PID, const_cast<LPSTR>("DeltaForceClient-Win64-Shipping.exe"), &module_entry, NULL);
    //if (result)
        //return true; //Doesn't need to be patched lol

    if (!VMMDLL_InitializePlugins(DmaData::vHandle))
    {
        LOG_ERROR("内存", "初始化 VMMDLL 插件失败。");
        return false;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    //LOG("[+] Plugin\n");
    /*

    */
    while (true)
    {
        BYTE bytes[4] = { 0 };
        DWORD i = 0;

        //auto nt = VMMDLL_VfsReadU(DmaData::vmm_handle, const_cast<LPSTR>("\\misc\\procinfo\\progress_percent.txt"), bytes, 3, &i, 0);
        auto nt = VMMDLL_VfsReadW(DmaData::vHandle, const_cast<LPWSTR>(L"\\misc\\procinfo\\progress_percent.txt"), bytes, 3, &i, 0);
        if (nt == VMMDLL_STATUS_SUCCESS && atoi(reinterpret_cast<LPSTR>(bytes)) == 100)
            break;
        LOG_DEBUG("内存", "查找进度=%d（如果持续 10 多秒仍为 0，请重启游戏主机）",
                  atoi(reinterpret_cast<LPSTR>(bytes)));
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    }


    //printf("跑1\n");


    //have to sleep a little or we try reading the file before the plugin initializes fully


    //printf("跑2\n");

    //LOG("[+] progress\n");

    VMMDLL_VFS_FILELIST2 VfsFileList;
    VfsFileList.dwVersion = VMMDLL_VFS_FILELIST_VERSION;
    VfsFileList.h = 0;
    VfsFileList.pfnAddDirectory = 0;
    VfsFileList.pfnAddFile = cbAddFile; //dumb af callback who made this system

    result = VMMDLL_VfsListU(DmaData::vHandle, const_cast<LPSTR>("\\misc\\procinfo\\"), &VfsFileList);
    if (!result)
        return false;
    //printf("跑3\n");
    //read the data from the txt and parse it
    const size_t buffer_size = cbSize;
    std::unique_ptr<BYTE[]> bytes(new BYTE[buffer_size]);
    DWORD j = 0;
    auto nt = VMMDLL_VfsReadW(DmaData::vHandle, const_cast<LPWSTR>(L"\\misc\\procinfo\\dtb.txt"), bytes.get(), buffer_size - 1, &j, 0);
    if (nt != VMMDLL_STATUS_SUCCESS)
        return false;
    //printf("跑4\n");
    std::vector<uint64_t> possible_dtbs = { };
    const size_t readLen = (j < buffer_size) ? static_cast<size_t>(j) : (buffer_size - 1);
    bytes[readLen] = '\0';
    std::string lines(reinterpret_cast<char*>(bytes.get()), readLen);
    std::istringstream iss(lines);
    std::string line = "";

    while (std::getline(iss, line))
    {
        Info info = { };

        std::istringstream info_ss(line);
        if (info_ss >> std::hex >> info.index >> std::dec >> info.process_id >> std::hex >> info.dtb >> info.kernelAddr >> info.name)
        {
            //printf("1..\n");
            if (info.process_id == 0) //parts that lack a name or have a NULL pid are suspects
                possible_dtbs.push_back(info.dtb);
            if (info.name.find("DeltaForceClie") != std::string::npos)
                possible_dtbs.push_back(info.dtb);
        }
    }
    //printf("跑5\n");
    //loop over possible dtbs and set the config to use it til we find the correct one
    for (size_t i = 0; i < possible_dtbs.size(); i++)
    {
        auto dtb = possible_dtbs[i];
        VMMDLL_ConfigSet(DmaData::vHandle, VMMDLL_OPT_PROCESS_DTB | DmaData::PID, dtb);
        //VMMDLL_ConfigSet(DmaData::vmm_handle, VMMDLL_OPT_PROCESS— | DmaData::PID, dtb);
        result = VMMDLL_Map_GetModuleFromNameU(DmaData::vHandle, DmaData::PID, const_cast<LPSTR>("DeltaForceClient-Win64-Shipping.exe"), &module_entry, NULL);
        if (result)
        {
            MemIO::SetProcessId(DmaData::PID, dtb);
            LOG_INFO("内存", "已修补 DTB：0x%llX", static_cast<unsigned long long>(dtb));
            //printf("\ndtb %llx,%d,%d\n", dtb, possible_dtbs.size(), i);//157f37000，7bd037000，7bf937000
            return true;

        }
    }
    //printf("跑6\n");
    //LOG("[-] Failed to patch module\n");
    return false;
}

void mem::ReadTArry(uint64_t Adr, int Count, uint64_t* actors) {
    if (Count <= 0 || !actors) return;
    (void)Read(Adr, actors, static_cast<size_t>(Count) * sizeof(uint64_t));
}

static const char* hexdigits =
"\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000"
"\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000"
"\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000"
"\000\001\002\003\004\005\006\007\010\011\000\000\000\000\000\000"
"\000\012\013\014\015\016\017\000\000\000\000\000\000\000\000\000"
"\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000"
"\000\012\013\014\015\016\017\000\000\000\000\000\000\000\000\000"
"\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000"
"\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000"
"\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000"
"\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000"
"\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000"
"\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000"
"\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000"
"\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000"
"\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000";


static uint8_t GetByte(const char* hex)
{
    return static_cast<uint8_t>((hexdigits[hex[0]] << 4) | (hexdigits[hex[1]]));
}


uint64_t mem::FindSignature(const char* signature, uint64_t range_start, uint64_t range_end, int PID)
{
    if (!signature || signature[0] == '\0' || range_start >= range_end)
        return 0;

    if (PID == 0)
        PID = DmaData::PID;

    std::vector<uint8_t> buffer(range_end - range_start);
    const bool readOk = PID == DmaData::PID
        ? Read(range_start, buffer.data(), buffer.size())
        : ReadVirtualForPid(PID, range_start, buffer.data(), buffer.size());
    if (!readOk)
        return 0;

    const char* pat = signature;
    uint64_t first_match = 0;
    for (uint64_t i = range_start; i < range_end; i++)
    {
        if (*pat == '?' || buffer[i - range_start] == GetByte(pat))
        {
            if (!first_match)
                first_match = i;

            if (!pat[2])
                break;

            pat += (*pat == '?') ? 2 : 3;
        }
        else
        {
            pat = signature;
            first_match = 0;
        }
    }

    return first_match;
}

bool c_keys::InitKeyboard()
{
    if (mem::IsLocal()) return true;
    if (mem::UseAtk() && atk_event_bus::IsBackendSupported()) {
        // ATK 的 HID 监听会在物理鼠键 class-service 回调中记录原始输入，
        // 并通过 R0->R3 EventHub 共享实时按键状态。UI/Aim 线程直接读该
        // 视图，不再扫描 win32k/gafAsyncKeyState，也不再自建轮询线程。
        LOG_INFO("输入", "热键状态已交由 ATK HID EventHub 监听。");
        return true;
    }
    std::string win = registry.QueryValue("HKLM\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\CurrentBuild", e_registry_type::sz);
    int Winver = 0;
    if (!win.empty())
        Winver = std::stoi(win);
    else
        return false;
    std::string ubr = registry.QueryValue("HKLM\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\UBR", e_registry_type::dword);
    int Ubr = 0;
    if (!ubr.empty())
        Ubr = std::stoi(ubr);
    else
        return false;
    this->win_logon_pid = mem::Get_Process_Id("winlogon.exe");
    if (Winver > 22000)
    {
        auto pids = mem::GetPidList("csrss.exe");
        for (size_t i = 0; i < pids.size(); i++)
        {
            auto pid = pids[i];

            PVMMDLL_MAP_MODULEENTRY win32k_module_info;
            if (!VMMDLL_Map_GetModuleFromNameW(DmaData::vHandle, pid, const_cast<LPWSTR>(L"win32ksgd.sys"), &win32k_module_info, VMMDLL_MODULE_FLAG_NORMAL))
            {
                if (!VMMDLL_Map_GetModuleFromNameW(DmaData::vHandle, pid, const_cast<LPWSTR>(L"win32k.sys"), &win32k_module_info, VMMDLL_MODULE_FLAG_NORMAL))
                {
                    LOG_WARN("输入", "无法获取 win32k 模块信息。");
                    return false;
                }
            }
            uintptr_t win32k_base = win32k_module_info->vaBase;
            size_t win32k_size = win32k_module_info->cbImageSize;
            //win32ksgd
            auto g_session_ptr = mem::FindSignature("48 8B 05 ? ? ? ? 48 8B 04 C8", win32k_base, win32k_base + win32k_size, pid);
            if (!g_session_ptr)
            {
                //win32k
                g_session_ptr = mem::FindSignature("48 8B 05 ? ? ? ? FF C9", win32k_base, win32k_base + win32k_size, pid);
                if (!g_session_ptr)
                {
                    LOG_WARN("输入", "无法定位 g_session_global_slots。");
                    return false;
                }
            }
            int relative = mem::ReadExpid<int>(g_session_ptr + 3, pid);
            uintptr_t g_session_global_slots = g_session_ptr + 7 + relative;
            uintptr_t user_session_state = 0;
            for (int i = 0; i < 4; i++)
            {
                user_session_state = mem::ReadExpid<uintptr_t>(mem::ReadExpid<uintptr_t>(mem::ReadExpid<uintptr_t>(g_session_global_slots, pid) + 8 * i, pid), pid);
                if (user_session_state > 0x7FFFFFFFFFFF)
                    break;
            }

            PVMMDLL_MAP_MODULEENTRY win32kbase_module_info;
            if (!VMMDLL_Map_GetModuleFromNameW(DmaData::vHandle, pid, const_cast<LPWSTR>(L"win32kbase.sys"), &win32kbase_module_info, VMMDLL_MODULE_FLAG_NORMAL))
            {
                LOG_WARN("输入", "无法获取 win32kbase 模块信息。");
                return false;
            }
            uintptr_t win32kbase_base = win32kbase_module_info->vaBase;
            size_t win32kbase_size = win32kbase_module_info->cbImageSize;

            //Unsure if this sig will work on all versions. (sig is from PostUpdateKeyStateEvent function. seems to exist in both older version and the new version of win32kbase that I have checked)
            uintptr_t ptr = mem::FindSignature("48 8D 90 ? ? ? ? E8 ? ? ? ? 0F 57 C0", win32kbase_base, win32kbase_base + win32kbase_size, pid);
            uint32_t session_offset = 0x0;
            if (ptr)
            {
                session_offset = mem::ReadExpid<uint32_t>(ptr + 3, pid);
                gafAsyncKeyStateExport = user_session_state + session_offset;

            }
            else
            {
                LOG_WARN("输入", "无法定位 gafAsyncKeyStateExport 偏移。");
                return false;
            }

            if (gafAsyncKeyStateExport > 0x7FFFFFFFFFFF) break;
        }
        if (gafAsyncKeyStateExport > 0x7FFFFFFFFFFF) {
            StartKeyPolling();
            return true;
        }
        return false;
    }
    else
    {
        PVMMDLL_MAP_EAT eat_map = NULL;
        PVMMDLL_MAP_EATENTRY eat_map_entry;
        bool result = VMMDLL_Map_GetEATU(DmaData::vHandle, mem::Get_Process_Id("winlogon.exe") | VMMDLL_PID_PROCESS_WITH_KERNELMEMORY, const_cast<LPSTR>("win32kbase.sys"), &eat_map);
        if (!result)
            return false;

        if (eat_map->dwVersion != VMMDLL_MAP_EAT_VERSION)
        {
            VMMDLL_MemFree(eat_map);
            eat_map_entry = NULL;
            return false;
        }

        for (int i = 0; i < eat_map->cMap; i++)
        {
            eat_map_entry = eat_map->pMap + i;
            if (strcmp(eat_map_entry->uszFunction, "gafAsyncKeyState") == 0)
            {
                gafAsyncKeyStateExport = eat_map_entry->vaFunction;

                break;
            }
        }

        VMMDLL_MemFree(eat_map);
        eat_map = NULL;
        if (gafAsyncKeyStateExport < 0x7FFFFFFFFFFF)
        {
            PVMMDLL_MAP_MODULEENTRY module_info;
            auto result = VMMDLL_Map_GetModuleFromNameW(DmaData::vHandle, mem::Get_Process_Id("winlogon.exe") | VMMDLL_PID_PROCESS_WITH_KERNELMEMORY, static_cast<LPCWSTR>(L"win32kbase.sys"), &module_info, VMMDLL_MODULE_FLAG_NORMAL);
            if (!result)
            {
                LOG_WARN("输入", "无法获取 win32kbase 模块信息。");
                return false;
            }

            char str[32];
            if (!VMMDLL_PdbLoad(DmaData::vHandle, mem::Get_Process_Id("winlogon.exe") | VMMDLL_PID_PROCESS_WITH_KERNELMEMORY, module_info->vaBase, str))
            {
                LOG_WARN("输入", "无法加载 win32kbase 的 PDB 符号文件。");
                return false;
            }

            uintptr_t gafAsyncKeyState;
            if (!VMMDLL_PdbSymbolAddress(DmaData::vHandle, str, const_cast<LPSTR>("gafAsyncKeyState"), &gafAsyncKeyState))
            {
                LOG_WARN("输入", "无法在 PDB 中定位 gafAsyncKeyState。");
                return false;
            }
            LOG_DEBUG("输入", "已定位 gafAsyncKeyState：0x%llX", static_cast<unsigned long long>(gafAsyncKeyState));
        }
        if (gafAsyncKeyStateExport > 0x7FFFFFFFFFFF) {
            StartKeyPolling();
            return true;
        }
        return false;
    }
}

void c_keys::UpdateMousePosition()
{
    if (mem::IsLocal()) {
        POINT cursor{};if (GetCursorPos(&cursor)) {mouse_positionx=cursor.x;mouse_positiony=cursor.y;}
        return;
    }
    if (gptCursorAsyncExport < 0x7FFFFFFFFFFF)
        return;

    struct {
        LONG x;
        LONG y;
    } pt = { 0 };

    if (!mem::ReadVirtualForPid(
            this->win_logon_pid | VMMDLL_PID_PROCESS_WITH_KERNELMEMORY,
            gptCursorAsyncExport, &pt, sizeof(pt)))
    {
        LOG_DEBUG("输入", "鼠标位置读取失败。");
        return;
    }
    //printf("mouse %d %d\n", pt.x, pt.y);
    mouse_positionx = pt.x;
    mouse_positiony = pt.y;
}

void c_keys::PublishKeyState(const uint8_t current[64])
{
    if (!current || !remoteKeyState) return;
    std::lock_guard<std::mutex> lock(remoteKeyState->mutex);
    uint8_t previous[64]{};
    std::memcpy(previous, remoteKeyState->state_bitmap, sizeof(previous));
    std::memcpy(remoteKeyState->state_bitmap, current, sizeof(previous));
    for (int vk = 0; vk < 256; ++vk) {
        const int byte = (vk * 2) / 8;
        const uint8_t bit = static_cast<uint8_t>(1u << ((vk % 4) * 2));
        if ((current[byte] & bit) && !(previous[byte] & bit))
            remoteKeyState->previous_state_bitmap[vk / 8] |= static_cast<uint8_t>(1u << (vk % 8));
    }
}

void c_keys::StartKeyPolling()
{
    if (mem::IsLocal()) return;
    if (mem::UseAtk() && atk_event_bus::IsBackendSupported()) return;
    if (keyPollThread.joinable()) return;
    if (gafAsyncKeyStateExport < 0x7FFFFFFFFFFF || !DmaData::vHandle) return;
    auto state = remoteKeyState;
    const int pid = this->win_logon_pid;
    const uint64_t addr = this->gafAsyncKeyStateExport;
    try {
        keyPollThread = std::thread([state, pid, addr]() {
            uint8_t current[64]{};
            while (!state->stop.load(std::memory_order_relaxed)) {
                if (mem::ReadVirtualForPid(
                        pid | VMMDLL_PID_PROCESS_WITH_KERNELMEMORY,
                        addr, current, sizeof(current))) {
                    std::lock_guard<std::mutex> lock(state->mutex);
                    uint8_t previous[64]{};
                    std::memcpy(previous, state->state_bitmap, sizeof(previous));
                    std::memcpy(state->state_bitmap, current, sizeof(current));
                    for (int vk = 0; vk < 256; ++vk) {
                        const int byte = (vk * 2) / 8;
                        const uint8_t bit = static_cast<uint8_t>(1u << ((vk % 4) * 2));
                        if ((current[byte] & bit) && !(previous[byte] & bit))
                            state->previous_state_bitmap[vk / 8] |= static_cast<uint8_t>(1u << (vk % 8));
                    }
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(8));
            }
        });
    } catch (...) {
    }
}

void c_keys::UpdateKeys()
{
    if (mem::IsLocal()) return;
    if (mem::UseAtk() && atk_event_bus::IsBackendSupported()) return;
    if (gafAsyncKeyStateExport < 0x7FFFFFFFFFFF || !DmaData::vHandle) return;
    uint8_t current[64]{};
    if (mem::ReadVirtualForPid(
            this->win_logon_pid | VMMDLL_PID_PROCESS_WITH_KERNELMEMORY,
            gafAsyncKeyStateExport, current, sizeof(current))) {
        PublishKeyState(current);
    }
}

bool c_keys::IsKeyDown(uint32_t virtual_key_code)
{
    if (virtual_key_code == 0 || virtual_key_code >= 256) return false;
    // 通用修饰键（SHIFT/CTRL/ALT）在异步按键位图中对应左右键两个独立槽位；
    // 左/右具体虚拟键保持独立，通用键才合并两侧状态。
    auto isDownLocal = [](uint32_t vk) {
        return (GetAsyncKeyState(static_cast<int>(vk)) & 0x8000) != 0;
    };
    if (mem::IsLocal()) {
        if (virtual_key_code == VK_SHIFT) return isDownLocal(VK_LSHIFT) || isDownLocal(VK_RSHIFT);
        if (virtual_key_code == VK_CONTROL) return isDownLocal(VK_LCONTROL) || isDownLocal(VK_RCONTROL);
        if (virtual_key_code == VK_MENU) return isDownLocal(VK_LMENU) || isDownLocal(VK_RMENU);
        return isDownLocal(virtual_key_code);
    }
    if (mem::UseAtk() && atk_event_bus::IsBackendSupported()) {
        return atk_event_bus::IsVirtualKeyDown(virtual_key_code);
    }
    if (gafAsyncKeyStateExport < 0x7FFFFFFFFFFF || !remoteKeyState)
        return false;
    // UI/Aim threads only read the background-polled bitmap. Never issue a
    // VMM read here: an ATK/backend stall must not freeze menu, hotkeys or
    // rendering behind a synchronous memory call.
    uint8_t snapshot[64]{};
    {
        std::lock_guard<std::mutex> lock(remoteKeyState->mutex);
        std::memcpy(snapshot, remoteKeyState->state_bitmap, sizeof(snapshot));
    }
    auto isDownBitmap = [&snapshot](uint32_t vk) {
        return (snapshot[(vk * 2 / 8)] & (1 << ((vk % 4) * 2))) != 0;
    };
    if (virtual_key_code == VK_SHIFT) {
        return isDownBitmap(VK_LSHIFT) || isDownBitmap(VK_RSHIFT);
    }
    if (virtual_key_code == VK_CONTROL) return isDownBitmap(VK_LCONTROL) || isDownBitmap(VK_RCONTROL);
    if (virtual_key_code == VK_MENU) return isDownBitmap(VK_LMENU) || isDownBitmap(VK_RMENU);
    return isDownBitmap(virtual_key_code);
}

void mem::scatterClear(VMMDLL_SCATTER_HANDLE h) {
    ScatterHandleState* state = AsScatterState(h);
    if (state) {
        std::lock_guard<std::mutex> lock(state->mutex);
        state->entries.clear();
        if (state->native) {
            VMMDLL_Scatter_Clear(
                state->native, DmaData::PID,
                VMMDLL_FLAG_NOCACHE | VMMDLL_FLAG_ZEROPAD_ON_FAIL);
        }
    }
    g_pendingScatterItems = 0;
    g_pendingScatterBytes = 0;
}

bool mem::IsValidPointer(uint64_t Ptr)
{
    return !(bool)(Ptr < 0x1000000 || Ptr > 0x7FFFFFF00000 || Ptr % sizeof(uint64_t));
}

void mem::scatterExec(VMMDLL_SCATTER_HANDLE h) {
    ScatterHandleState* state = AsScatterState(h);
    if (!state) return;
    if (atk_chain::DirectVmExitEnabled()) {
        std::lock_guard<std::mutex> lock(state->mutex);
        constexpr uint32_t kDirectReadBudget = 48u * 1024u;
        std::vector<atk_chain::Item> items;
        std::vector<std::size_t> bindings;
        for (std::size_t entryIndex = 0u;
             entryIndex < state->entries.size(); ++entryIndex) {
            ScatterEntry& entry = state->entries[entryIndex];
            entry.data.assign(entry.size, 0u);
            entry.ok = false;
            for (uint32_t offset = 0u; offset < entry.size;) {
                const uint32_t chunk =
                    (std::min)(entry.size - offset, kDirectReadBudget);
                atk_chain::Item item{};
                item.baseAddress =
                    entry.address + static_cast<uint64_t>(offset);
                item.flags = atk_chain::kFlagVirtual;
                item.hopCount = 0u;
                item.finalLength = chunk;
                item.outputBuffer = entry.data.data() + offset;
                items.push_back(item);
                bindings.push_back(entryIndex);
                offset += chunk;
            }
        }
        std::vector<atk_chain::Result> results(items.size());
        const bool transportOk =
            items.empty() ||
            atk_chain::ReadBatch(items.data(), items.size(), results.data());
        if (transportOk) {
            std::vector<uint32_t> totalItems(state->entries.size(), 0u);
            std::vector<uint32_t> okItems(state->entries.size(), 0u);
            for (std::size_t itemIndex = 0u; itemIndex < items.size();
                 ++itemIndex) {
                const std::size_t entryIndex = bindings[itemIndex];
                ++totalItems[entryIndex];
                if (results[itemIndex].status == atk_chain::kStatusOk &&
                    results[itemIndex].bytesRead ==
                        items[itemIndex].finalLength) {
                    ++okItems[entryIndex];
                }
            }
            for (std::size_t entryIndex = 0u;
                 entryIndex < state->entries.size(); ++entryIndex) {
                state->entries[entryIndex].ok =
                    totalItems[entryIndex] != 0u &&
                    okItems[entryIndex] == totalItems[entryIndex];
            }
        }
        g_pendingScatterItems = 0;
        g_pendingScatterBytes = 0;
        return;
    }

    {
        std::lock_guard<std::mutex> lock(state->mutex);
        if (!EnsureNativeScatterLocked(*state)) return;
        VMMDLL_Scatter_ExecuteRead(state->native);
    }
    ++g_threadReadIoStats.batches;
    g_threadReadIoStats.items += g_pendingScatterItems;
    g_threadReadIoStats.bytes += g_pendingScatterBytes;
    AddGlobalReadIo(g_pendingScatterItems, g_pendingScatterBytes);
    g_pendingScatterItems = 0;
    g_pendingScatterBytes = 0;
}

VMMDLL_SCATTER_HANDLE mem::scatterInit() {
    auto state = std::make_unique<ScatterHandleState>();
    return static_cast<VMMDLL_SCATTER_HANDLE>(state.release());
}

bool mem::ReadBatchChecked(ReadSpec* specs, size_t count, bool* ok)
{
    if (ok) {
        for (size_t i = 0; i < count; ++i) ok[i] = false;
    }
    if (!specs || !count) return false;
    const auto zeroReadableSpecs = [&]() {
        for (size_t i = 0; i < count; ++i) {
            if (specs[i].addr && specs[i].buf && specs[i].size) {
                std::memset(specs[i].buf, 0, specs[i].size);
            }
        }
    };

    // VMCALL 模式下主数据面必须走 READ_CHAIN；任何失败都显式返回，
    // 禁止静默回落 ATKd/VMM scatter。
    if (atk_chain::DirectVmExitEnabled()) {
        bool anyReadable = false;
        bool allOk = true;
        if (isCr3) {
            for (size_t i = 0; i < count; ++i) {
                const ReadSpec& spec = specs[i];
                if (!spec.addr || !spec.buf || !spec.size) continue;
                anyReadable = true;
                std::memset(spec.buf, 0, spec.size);
                const bool itemOk = exact_memory::Read(
                    spec.addr, spec.buf, spec.size, true,
                    [](uint64_t, void*, size_t) { return false; },
                    [](uint64_t at, uint64_t& physical) {
                        return atk_chain::TranslateVirtual(at, &physical);
                    },
                    [](uint64_t at, void* out, size_t bytes) {
                        return atk_chain::ReadPhysical(at, out, bytes);
                    });
                if (ok) ok[i] = itemOk;
                allOk = allOk && itemOk;
            }
            return anyReadable ? allOk : true;
        }

        constexpr uint32_t kDirectReadBudget = 48u * 1024u;
        std::vector<atk_chain::Item> items;
        std::vector<std::size_t> itemSpecIndices;
        std::vector<atk_chain::Result> results;
        for (size_t i = 0; i < count; ++i) {
            const ReadSpec& spec = specs[i];
            if (!spec.addr || !spec.buf || !spec.size) continue;
            anyReadable = true;
            auto* base = static_cast<uint8_t*>(spec.buf);
            if (spec.addr >
                (std::numeric_limits<uint64_t>::max)() -
                    static_cast<uint64_t>(spec.size - 1u)) {
                std::memset(spec.buf, 0, spec.size);
                if (ok) ok[i] = false;
                allOk = false;
                continue;
            }
            for (uint32_t offset = 0u; offset < spec.size;) {
                const uint32_t chunk =
                    (std::min)(spec.size - offset, kDirectReadBudget);
                atk_chain::Item item{};
                item.baseAddress = spec.addr + static_cast<uint64_t>(offset);
                item.flags = atk_chain::kFlagVirtual;
                item.hopCount = 0u;
                item.finalLength = chunk;
                item.outputBuffer = base + offset;
                items.push_back(item);
                itemSpecIndices.push_back(i);
                offset += chunk;
            }
        }
        if (!anyReadable) return true;
        results.assign(items.size(), atk_chain::Result{});
        const bool transportOk =
            atk_chain::ReadBatch(items.data(), items.size(), results.data());
        std::vector<bool> specOk(count, false);
        if (transportOk) {
            std::vector<uint32_t> specItemCount(count, 0u);
            std::vector<uint32_t> specOkItemCount(count, 0u);
            for (size_t itemIndex = 0u; itemIndex < items.size(); ++itemIndex) {
                const std::size_t specIndex = itemSpecIndices[itemIndex];
                ++specItemCount[specIndex];
                const bool itemOk =
                    results[itemIndex].status == atk_chain::kStatusOk &&
                    results[itemIndex].bytesRead ==
                        items[itemIndex].finalLength;
                if (itemOk) ++specOkItemCount[specIndex];
            }
            for (size_t i = 0; i < count; ++i) {
                if (!specs[i].addr || !specs[i].buf || !specs[i].size) continue;
                specOk[i] = specItemCount[i] != 0u &&
                            specOkItemCount[i] == specItemCount[i];
            }
        }
        for (size_t i = 0; i < count; ++i) {
            if (!specs[i].addr || !specs[i].buf || !specs[i].size) continue;
            const bool itemOk = specOk[i];
            if (!itemOk) std::memset(specs[i].buf, 0, specs[i].size);
            if (ok) ok[i] = itemOk;
            allOk = allOk && itemOk;
        }
        return allOk;
    }

    // 非 VMCALL 模式保持原有链式读取优先、VMM scatter 兜底行为。
    if (!isCr3 && atk_chain::Available()) {
        mem_batch::MapResult mapped = mem_batch::MapResult::NeedsVmmFallback;
        std::vector<atk_chain::Item> items;
        std::vector<std::size_t> specIndices;
        std::vector<atk_chain::Result> results;
        bool transportOk = false;
        bool atkMayHaveWritten = false;
        try {
            mapped = mem_batch::BuildDirectItems(specs, count, &items, &specIndices);
            if (mapped == mem_batch::MapResult::Ready) {
                atkMayHaveWritten = true;
                results.resize(items.size());
                transportOk = atk_chain::ReadBatch(
                    items.data(), items.size(), results.data());
            }
        } catch (...) {
            mapped = mem_batch::MapResult::NeedsVmmFallback;
            transportOk = false;
        }
        if (mapped == mem_batch::MapResult::NoReadableSpecs) return true;
        if (mapped == mem_batch::MapResult::Ready && transportOk) {
            // ReadBatch 已在内部记录批读统计，这里不再重复计数。
            return mem_batch::ApplyDirectResults(
                specs, count, specIndices, items, results, ok);
        }
        if (atkMayHaveWritten) zeroReadableSpecs();
    }

    static thread_local VMMDLL_SCATTER_HANDLE h = nullptr;
    if (!h) h = scatterInit();
    if (!h) return false;
    for (size_t i = 0; i < count; ++i) {
        if (!specs[i].addr || !specs[i].buf || !specs[i].size) continue;
        scatterPrep(h, specs[i].addr, static_cast<int>(specs[i].size));
    }
    scatterExec(h);
    bool allOk = true;
    for (size_t i = 0; i < count; ++i) {
        if (!specs[i].addr || !specs[i].buf || !specs[i].size) continue;
        DWORD bytesRead = 0;
        mem::scatterRead(
            h, specs[i].addr, specs[i].size,
            static_cast<PBYTE>(specs[i].buf), &bytesRead);
        const bool itemOk =
            bytesRead == specs[i].size;
        if (!itemOk) std::memset(specs[i].buf, 0, specs[i].size);
        if (ok) ok[i] = itemOk;
        allOk = allOk && itemOk;
    }
    scatterClear(h);
    return allOk;
}

void mem::ReadBatch(ReadSpec* specs, size_t count)
{
    (void)ReadBatchChecked(specs, count, nullptr);
}

void mem::scatterDestroy(VMMDLL_SCATTER_HANDLE h) {
    ScatterHandleState* state = AsScatterState(h);
    if (!state) return;
    if (state->native) VMMDLL_Scatter_CloseHandle(state->native);
    delete state;
}

void mem::scatterPrep(VMMDLL_SCATTER_HANDLE h, uint64_t address, int size) {
    ScatterHandleState* state = AsScatterState(h);
    if (!state || size <= 0) return;
    std::lock_guard<std::mutex> lock(state->mutex);
    if (atk_chain::DirectVmExitEnabled()) {
        ScatterEntry entry;
        entry.address = address;
        entry.size = static_cast<uint32_t>(size);
        entry.data.resize(entry.size);
        state->entries.push_back(std::move(entry));
        ++g_pendingScatterItems;
        g_pendingScatterBytes += static_cast<uint64_t>(size);
        return;
    }
    if (EnsureNativeScatterLocked(*state) &&
        VMMDLL_Scatter_Prepare(state->native, address, size)) {
        ++g_pendingScatterItems;
        g_pendingScatterBytes += static_cast<uint64_t>(size);
    }
}

void mem::scatterRead(VMMDLL_SCATTER_HANDLE hS, QWORD addr, DWORD size, PBYTE pb, PDWORD pcbRead)
{
    DWORD ignoredBytes = 0u;
    if (!pcbRead) pcbRead = &ignoredBytes;
    *pcbRead = 0u;
    ScatterHandleState* state = AsScatterState(hS);
    if (!state || !pb || size == 0u) return;
    std::lock_guard<std::mutex> lock(state->mutex);
    if (atk_chain::DirectVmExitEnabled()) {
        std::memset(pb, 0, size);
        for (const ScatterEntry& entry : state->entries) {
            if (entry.address == addr && entry.size == size) {
                if (entry.ok && entry.data.size() == size) {
                    std::memcpy(pb, entry.data.data(), size);
                    *pcbRead = size;
                }
                return;
            }
        }
        return;
    }
    if (!EnsureNativeScatterLocked(*state)) return;
    VMMDLL_Scatter_Read(state->native, addr, size, pb, pcbRead);
}


void mem::RefreshConfigSet()
{
    if (IsLocal()) return;
    // VMCALL 数据面不经过 VMM，30Hz 清理 VMM 缓存只会让 CR3 线程等低频元数据
    // 查询反复回落到 ATKd，因此直调模式下跳过。
    if (atk_chain::DirectVmExitEnabled()) return;
    VMMDLL_ConfigSet(DmaData::vHandle, VMMDLL_OPT_REFRESH_FREQ_MEM_PARTIAL, 1);
    if (!isCr3) {
        VMMDLL_ConfigSet(DmaData::vHandle, VMMDLL_OPT_REFRESH_FREQ_TLB_PARTIAL, 1);
    }

}
void mem::RefreshConfigSetALL()
{
    if (IsLocal()) return;
    VMMDLL_ConfigSet(DmaData::vHandle, VMMDLL_OPT_REFRESH_ALL, 1);
}

std::string mem::RegistryQueryValue(std::string path, DWORD type) {
    BYTE buffer[0x128];
    DWORD _type = (DWORD)type;
    DWORD size = sizeof(buffer);

    if (!VMMDLL_WinReg_QueryValueExU(DmaData::vHandle, (LPSTR)path.c_str(), &_type, buffer, &size))
    {
        return std::string();
    }

    std::wstring wstr = std::wstring((wchar_t*)buffer);
    return std::string(wstr.begin(), wstr.end());
}

std::vector<int> mem::GetPidList(std::string name)
{
    PVMMDLL_PROCESS_INFORMATION process_info = NULL;
    DWORD total_processes = 0;
    std::vector<int> list = { };

    if (!VMMDLL_ProcessGetInformationAll(DmaData::vHandle, &process_info, &total_processes))
    {
        return list;
    }

    for (size_t i = 0; i < total_processes; i++)
    {
        auto process = process_info[i];
        if (strstr(process.szNameLong, name.c_str()))
            list.push_back(process.dwPID);
    }

    return list;
}

bool mem::InitRemoteKeyDetection() {
    if (IsLocal()) return true;
    std::string win = RegistryQueryValue("HKLM\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\CurrentBuild", REG_SZ);
    int Winver = 0;
    if (win.empty()) {
        return false;
    }
    Winver = stoi(win);
    win_logon_pid = Get_Process_Id("winlogon.exe");
    if (Winver > 22000) {
        auto pids = GetPidList("csrss.exe");
        for (size_t i = 0; i < pids.size(); i++)
        {
            auto pid = pids[i];
            uintptr_t tmp = VMMDLL_ProcessGetModuleBaseU(DmaData::vHandle, pid, (LPSTR)"win32ksgd.sys");
            uintptr_t g_session_global_slots = tmp + 0x3110;
            uintptr_t user_session_state = RAM<uintptr_t>(pid, RAM<uintptr_t>(pid, RAM<uintptr_t>(pid, g_session_global_slots)));
            gafAsyncKeyStateExport = user_session_state + 0x3690;
            if (gafAsyncKeyStateExport > 0x7FFFFFFFFFFF)
                break;
        }
        if (gafAsyncKeyStateExport > 0x7FFFFFFFFFFF)
            return true;
        return false;
    }
    else
    {
        PVMMDLL_MAP_EAT eat_map = NULL;
        PVMMDLL_MAP_EATENTRY eat_map_entry;
        bool result = VMMDLL_Map_GetEATU(DmaData::vHandle, Get_Process_Id("winlogon.exe") | VMMDLL_PID_PROCESS_WITH_KERNELMEMORY, (LPSTR)"win32kbase.sys", &eat_map);
        if (!result)
            return false;

        if (eat_map->dwVersion != VMMDLL_MAP_EAT_VERSION)
        {
            VMMDLL_MemFree(eat_map);
            eat_map_entry = NULL;
            return false;
        }

        for (int i = 0; i < eat_map->cMap; i++)
        {
            eat_map_entry = eat_map->pMap + i;
            if (strcmp(eat_map_entry->uszFunction, "gafAsyncKeyState") == 0)
            {
                gafAsyncKeyStateExport = eat_map_entry->vaFunction;
                break;
            }
        }

        VMMDLL_MemFree(eat_map);
        eat_map = NULL;
        if (gafAsyncKeyStateExport > 0x7FFFFFFFFFFF)
            return true;
        return false;
    }
}

uint64_t mem::FindAddr(uint64_t addr)
{
    if (IsLocal()) return 0;
    // 第一步：读缓存（共享锁）
    {
        std::shared_lock lock(mutexDec);  // RAII锁 (C++17)
        if (auto it = valist.find(addr); it != valist.end()) {
            return it->second;  // 命中缓存直接返回
        }
    }

    // 第二步：物理转换（无锁）
    ULONG64 physicalAddr = 0;
    const bool translated = atk_chain::DirectVmExitEnabled()
        ? atk_chain::TranslateVirtual(addr, &physicalAddr)
        : VMMDLL_MemVirt2Phys(
              DmaData::vHandle, DmaData::PID, addr, &physicalAddr) != FALSE;
    if (!translated) {
        return 0;  // 转换失败
    }

    // 第三步：写入缓存（独占锁+双重检查）
    {
        std::unique_lock lock(mutexDec);

        // 双重检查：可能其他线程已写入
        if (auto it = valist.find(addr); it != valist.end()) {
            return it->second;
        }

        auto [it, inserted] = valist.emplace(addr, physicalAddr);
        return it->second;
    }

    return physicalAddr;
}


bool mem::Readdata(uint64_t addr, void* buffer, _In_ DWORD cb)
{
    return Read(addr, buffer, cb);
}
