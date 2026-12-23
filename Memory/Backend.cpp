#include "Mem.h"
#include "IntelLocalClient.h"
#include "SjzCoordClient.h"
#include "LocalScatter.hpp"
#include <TlHelp32.h>
#include <atomic>
#include <cstdio>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <unordered_set>

namespace {
std::atomic<mem::ReaderBackend> selected{mem::ReaderBackend::Dma};
intel_local::Client localClient;
sjz_coord::Client coordClient;
std::shared_mutex scatterMutex;
std::unordered_set<local_scatter::Batch*> batches;
std::mutex bindMutex;

// 本地驱动类后端的统一转发：IntelLocal 与 SjzCoord 的 ABI 各异，
// 但签名对齐后可用同一组行文。
bool DriverOpen() {
    return mem::UseSjzCoord() ? coordClient.Open() : localClient.Open();
}
void DriverClose() {
    if (mem::UseSjzCoord()) coordClient.Close(); else localClient.Close();
}
bool DriverReady() {
    return mem::UseSjzCoord() ? coordClient.Ready() : localClient.Ready();
}
bool DriverBound() {
    return mem::UseSjzCoord() ? coordClient.Bound() : localClient.Bound();
}
std::uint64_t DriverIdentity() {
    return mem::UseSjzCoord() ? coordClient.Identity() : localClient.Identity();
}
std::uint32_t DriverProcessId() {
    return mem::UseSjzCoord() ? coordClient.ProcessId() : localClient.ProcessId();
}
bool DriverBind(std::uint32_t pid) {
    return mem::UseSjzCoord() ? coordClient.BindProcess(pid) : localClient.BindProcess(pid);
}
// Resolve module base directly via the driver (vt_hook GET_MODULE_BASE).
// Returns 0 for the SJZ backend or on failure (caller falls back to walk).
std::uint64_t DriverModuleBase(const wchar_t* name) {
    if (mem::UseSjzCoord()) return 0;
    return localClient.ModuleBase(name);
}
DWORD DriverError() {
    return mem::UseSjzCoord() ? coordClient.LastError() : localClient.LastError();
}
bool DriverRead(std::uint64_t address, void* buffer, std::size_t size) {
    return mem::UseSjzCoord() ? coordClient.Read(address, buffer, size)
                              : localClient.Read(address, buffer, size);
}
void DriverReadBatch(std::vector<intel_local::ReadRequest>& reads) {
    if (mem::UseSjzCoord()) {
        static thread_local std::vector<sjz_coord::ReadRequest> sreads;
        sreads.clear();
        sreads.reserve(reads.size());
        for (auto& r : reads) sreads.push_back({r.address, r.buffer, r.size, 0, false});
        coordClient.ReadBatch(sreads);
        for (std::size_t i = 0; i < reads.size(); ++i) {
            reads[i].bytesRead = sreads[i].bytesRead;
            reads[i].ok = sreads[i].ok;
        }
    } else {
        localClient.ReadBatch(reads);
    }
}

// --- PEB-based module base fallback ---
// ACE 会在受保护进程上拒绝 CreateToolhelp32Snapshot(TH32CS_SNAPMODULE)(err=5)。
// 退路：NtQueryInformationProcess 取 PEB，再用本地驱动直接读取 PEB->Ldr 模块链表
// 解析出模块基址；主模块也可直接取 PEB+0x10(ImageBaseAddress)。
struct PBI_LOCAL { void* Reserved1; void* PebBaseAddress; void* Reserved2[2];
                   unsigned long long UniqueProcessId; void* Reserved3; };
typedef long (__stdcall *pNtQueryInformationProcess_t)(void*, unsigned long, void*,
                                                       unsigned long, unsigned long*);
pNtQueryInformationProcess_t ResolveNtQIP() {
    static pNtQueryInformationProcess_t fn = reinterpret_cast<pNtQueryInformationProcess_t>(
        GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationProcess"));
    return fn;
}
bool DevReadPtr(std::uint64_t addr, std::uint64_t& out) {
    out = 0; return DriverRead(addr, &out, sizeof(out));
}
std::uint64_t PEBModuleBaseByWalk(int pid, const std::wstring& wideName) {
    auto ntqip = ResolveNtQIP();
    if (!ntqip) return 0;
    // 保护进程的 PROCESS_QUERY_INFORMATION 需 SeDebugPrivilege；
    // 普通/继承令牌里该权限常为禁用，回退到 LIMITED（同样可取 ProcessBasicInformation）。
    HANDLE hp = OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, static_cast<DWORD>(pid));
    if (!hp) hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, static_cast<DWORD>(pid));
    if (!hp) return 0;
    PBI_LOCAL pbi{};
    unsigned long ret = 0;
    long st = ntqip(hp, 0 /*ProcessBasicInformation*/, &pbi, sizeof(pbi), &ret);
    CloseHandle(hp);
    if (st < 0 || !pbi.PebBaseAddress) return 0;
    const std::uint64_t peb = reinterpret_cast<std::uintptr_t>(pbi.PebBaseAddress);
    std::uint64_t ldr = 0, imgbase = 0;
    DevReadPtr(peb + 0x18, ldr);
    DevReadPtr(peb + 0x10, imgbase);
    if (ldr) {
        const std::uint64_t head = ldr + 0x10;
        std::uint64_t cur = 0;
        if (DevReadPtr(head, cur)) {
            int guard = 0;
            while (cur && cur != head && guard++ < 2048) {
                std::uint64_t dllBase = 0;
                if (!DevReadPtr(cur + 0x30, dllBase)) break;
                struct { unsigned short Length; unsigned short MaximumLength;
                         unsigned int pad; std::uint64_t Buffer; } us{};
                if (DriverRead(cur + 0x58, &us, sizeof(us)) && us.Buffer &&
                    us.Length > 1 && us.Length < 520) {
                    wchar_t nameBuf[260] = {0};
                    if (DriverRead(us.Buffer, nameBuf, us.Length) &&
                        _wcsicmp(nameBuf, wideName.c_str()) == 0)
                        return dllBase;
                }
                if (!DevReadPtr(cur, cur)) break; // Flink 在 +0x00
            }
        }
    }
    if (imgbase) {
        unsigned short mz = 0;
        if (DriverRead(imgbase, &mz, sizeof(mz)) && mz == 0x5A4D) return imgbase;
    }
    return 0;
}
// ACE 会让 CreateToolhelp32Snapshot(SNAPPROCESS) 枚举为空 -> 用 K32EnumProcesses
// + QueryFullProcessImageNameW 按镜像名反查 PID。
int ResolvePidByImage(const std::wstring& wideName) {
    typedef BOOL (WINAPI *PFN_Enum)(DWORD*, DWORD, DWORD*);
    static PFN_Enum fn = reinterpret_cast<PFN_Enum>(
        GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "K32EnumProcesses"));
    if (!fn) {
        HMODULE ps = LoadLibraryW(L"psapi.dll");
        fn = ps ? reinterpret_cast<PFN_Enum>(GetProcAddress(ps, "EnumProcesses")) : nullptr;
    }
    if (!fn) { return 0; }
    static DWORD pids[8192];
    DWORD needed = 0;
    if (!fn(pids, sizeof(pids), &needed)) { return 0; }
    const DWORD count = needed / sizeof(DWORD);
    int opened = 0;
    for (DWORD i = 0; i < count; ++i) {
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pids[i]);
        if (!h) continue;
        ++opened;
        wchar_t path[MAX_PATH] = {0};
        DWORD sz = MAX_PATH;
        int found = 0;
        if (QueryFullProcessImageNameW(h, 0, path, &sz)) {
            const wchar_t* base = wcsrchr(path, L'\\');
            base = base ? base + 1 : path;
            if (_wcsicmp(base, wideName.c_str()) == 0) found = static_cast<int>(pids[i]);
        }
        CloseHandle(h);
        if (found) { return found; }
    }
    return 0;
}
// 兜底：若 NtQuerySystemInformation 被壳/保护 hook 导致进程枚举不全，
// 用 EnumWindows + GetWindowThreadProcessId 从游戏窗口反查 PID。
struct WinCtx { const std::wstring* name; int pid; };
BOOL CALLBACK EnumWinCb(HWND hwnd, LPARAM lp) {
    auto* ctx = reinterpret_cast<WinCtx*>(lp);
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (!pid) return TRUE;
    wchar_t cls[256] = {0};
    GetClassNameW(hwnd, cls, 256);
    const bool isUnreal = (_wcsicmp(cls, L"UnrealWindow") == 0);
    bool nameMatch = false;
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (h) {
        wchar_t path[MAX_PATH] = {0};
        DWORD sz = MAX_PATH;
        if (QueryFullProcessImageNameW(h, 0, path, &sz)) {
            const wchar_t* b = wcsrchr(path, L'\\');
            b = b ? b + 1 : path;
            if (_wcsicmp(b, ctx->name->c_str()) == 0) nameMatch = true;
        }
        CloseHandle(h);
    }
    if (nameMatch || isUnreal) { ctx->pid = static_cast<int>(pid); return FALSE; }
    return TRUE;
}
int ResolvePidByWindow(const std::wstring& wideName) {
    WinCtx ctx{ &wideName, 0 };
    EnumWindows(EnumWinCb, reinterpret_cast<LPARAM>(&ctx));
    return ctx.pid;
}
} // namespace
namespace mem {
bool SelectBackend(ReaderBackend backend) {
    // Switching live worker/scatter backends would reinterpret opaque handles.
    if (DmaData::vHandle || localClient.Ready() || coordClient.Ready()) return backend==selected.load();
    selected.store(backend);
    return true;
}
bool IsLocal() {
    const auto backend = selected.load();
    return backend==ReaderBackend::IntelLocal || backend==ReaderBackend::SjzCoord;
}
bool UseSjzCoord() { return selected.load()==ReaderBackend::SjzCoord; }
bool UseAtkf1() { return selected.load()==ReaderBackend::Atkf1; }
bool InitializeLocal() { return IsLocal() && DriverOpen(); }
bool LocalDeviceReady() { return DriverReady(); }
void CloseLocal() { DriverClose(); }
bool ReaderReady() { return IsLocal() ? DriverBound() : DmaData::vHandle!=nullptr; }
std::uint64_t ReaderIdentity() {
    return IsLocal() ? (DriverIdentity() | (1ULL<<63)) :
        static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(DmaData::vHandle));
}
unsigned long LocalError() { return DriverError(); }
int LocalProcessId(const char* name) {
    if (!name || !*name) return 0;
    const std::wstring wideName(name,name+std::strlen(name));
    const auto snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
    int found=0;
    if (snapshot!=INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W entry{};entry.dwSize=sizeof(entry);
        if (Process32FirstW(snapshot,&entry)) do {
            if (_wcsicmp(entry.szExeFile,wideName.c_str())==0) { found=static_cast<int>(entry.th32ProcessID);break; }
        } while (Process32NextW(snapshot,&entry));
        CloseHandle(snapshot);
    }
    // ACE 下 Toolhelp 进程枚举可能为空，回退到 K32EnumProcesses + 镜像名匹配。
    int res = found ? found : ResolvePidByImage(wideName);
    if (!res) res = ResolvePidByWindow(wideName);
    return res;
}
std::uint64_t LocalModule(int pid,const char* name) {
    if (pid<=0 || !name || !*name) return 0;
    const std::wstring wideName(name,name+std::strlen(name));
    std::lock_guard<std::mutex> lock(bindMutex);
    if (!DriverBind(static_cast<std::uint32_t>(pid))) { return 0; }
    const auto identity=DriverIdentity();
    std::uint64_t base=0;
    // Prefer the driver's own GET_MODULE_BASE (vt_hook) -- reliable under ACE
    // where Toolhelp is denied and the PEB walk can be flaky.
    base = DriverModuleBase(wideName.c_str());
    if (base != 0) {
        return DriverBound() && DriverProcessId()==static_cast<std::uint32_t>(pid) &&
            identity==DriverIdentity() ? base : 0;
    }
    HANDLE snapshot=INVALID_HANDLE_VALUE;
    for (int attempt=0;attempt<4;++attempt) {
        snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE|TH32CS_SNAPMODULE32,pid);
        if (snapshot!=INVALID_HANDLE_VALUE || GetLastError()!=ERROR_BAD_LENGTH) break;
    }
    if (snapshot!=INVALID_HANDLE_VALUE) {
        MODULEENTRY32W module{};module.dwSize=sizeof(module);
        if (Module32FirstW(snapshot,&module)) do {
            if (_wcsicmp(module.szModule,wideName.c_str())==0) {
                base=reinterpret_cast<std::uintptr_t>(module.modBaseAddr);break;
            }
        } while (Module32NextW(snapshot,&module));
        CloseHandle(snapshot);
    }
    // ACE 下 Toolhelp 会被拒，回退到驱动读 PEB 模块链表。
    if (base==0) base=PEBModuleBaseByWalk(pid,wideName);
    return DriverBound() && DriverProcessId()==static_cast<std::uint32_t>(pid) &&
        identity==DriverIdentity() ? base : 0;
}
bool LocalReadForPid(int pid,std::uint64_t address,void* buffer,std::size_t size) {
    if (pid<=0) {
        if (buffer && size && size<=64u*1024u*1024u) std::memset(buffer,0,size);
        return false;
    }
    // vt_hook: ReadForPid checks the bound PID and cached liveness inside the
    // client, so a hot read no longer pays 3 extra mutex/QueryProcess rounds.
    const bool ok = mem::UseSjzCoord()
        ? coordClient.ReadForPid(static_cast<std::uint32_t>(pid),address,buffer,size)
        : localClient.ReadForPid(static_cast<std::uint32_t>(pid),address,buffer,size);
    if (!ok && buffer && size && size<=64u*1024u*1024u) std::memset(buffer,0,size);
    return ok;
}
bool ReconnectProcess(const char* name) {
    if (IsLocal()) {
        DriverClose();
        if (!DriverOpen()) {DmaData::PID=0;Baseaddr=0;return false;}
    }
    RefreshConfigSetALL();
    DmaData::PID=Get_Process_Id(name);
    Baseaddr=Get_Moduleaddr(DmaData::vHandle,DmaData::PID,name);
    return DmaData::PID>0 && Baseaddr!=0 && ReaderReady();
}
bool ReadCompat(std::uint64_t address,void* buffer,std::size_t size,std::uint64_t dmaFlags) {
    if (IsLocal()) return Read(address,buffer,size);
    if (size>0xFFFFFFFFULL) return false;
    return VMMDLL_MemReadEx(DmaData::vHandle,DmaData::PID,address,static_cast<PBYTE>(buffer),
        static_cast<DWORD>(size),nullptr,dmaFlags)!=FALSE;
}
VMMDLL_SCATTER_HANDLE LocalScatterInit() {
    auto batch=std::make_unique<local_scatter::Batch>();
    std::unique_lock<std::shared_mutex> lock(scatterMutex);
    batches.insert(batch.get());
    return reinterpret_cast<VMMDLL_SCATTER_HANDLE>(batch.release());
}
void LocalScatterClear(VMMDLL_SCATTER_HANDLE handle) {
    std::shared_lock<std::shared_mutex> lock(scatterMutex);
    auto* batch=reinterpret_cast<local_scatter::Batch*>(handle);
    if (batches.count(batch)) batch->Clear();
}
void LocalScatterDestroy(VMMDLL_SCATTER_HANDLE handle) {
    std::unique_lock<std::shared_mutex> lock(scatterMutex);
    auto* batch=reinterpret_cast<local_scatter::Batch*>(handle);
    if (batches.erase(batch)) delete batch;
}
void LocalScatterPrepare(VMMDLL_SCATTER_HANDLE handle,std::uint64_t address,int size) {
    std::shared_lock<std::shared_mutex> lock(scatterMutex);
    auto* batch=reinterpret_cast<local_scatter::Batch*>(handle);
    if (size>0 && batches.count(batch)) batch->Prepare(address,static_cast<std::size_t>(size));
}
void LocalScatterExecute(VMMDLL_SCATTER_HANDLE handle) {
    // Keep the registry shared lock for the whole execution: Destroy waits for
    // exclusive ownership before deleting the Batch, so it cannot free this
    // object mid-read. Different handles still execute concurrently.
    std::shared_lock<std::shared_mutex> lock(scatterMutex);
    auto* batch=reinterpret_cast<local_scatter::Batch*>(handle);
    if (!batches.count(batch)) return;
    const auto identity=ReaderIdentity();
    batch->Execute(identity,[](std::vector<local_scatter::Request>& requests) {
        static thread_local std::vector<intel_local::ReadRequest> reads;
        reads.clear();
        reads.reserve(requests.size());
        for (auto& request:requests) reads.push_back({request.address,request.buffer,request.size,0,false});
        DriverReadBatch(reads);
        for (std::size_t i=0;i<requests.size();++i) {
            requests[i].bytesRead=reads[i].bytesRead;requests[i].ok=reads[i].ok;
        }
    },[] { return ReaderIdentity(); });
}
void LocalScatterRead(VMMDLL_SCATTER_HANDLE handle,std::uint64_t address,unsigned long size,
                      unsigned char* buffer,unsigned long* bytesRead) {
    if (bytesRead) *bytesRead=0;
    std::shared_lock<std::shared_mutex> lock(scatterMutex);
    auto* batch=reinterpret_cast<local_scatter::Batch*>(handle);
    std::size_t got=0;
    if (batches.count(batch)) {
        const auto identity=ReaderIdentity();
        batch->Read(address,buffer,size,got,identity);
        if (identity!=ReaderIdentity()) {
            if (buffer && size<=256u*1024u*1024u) std::memset(buffer,0,size);
            got=0;
        }
    } else if (buffer && size<=256u*1024u*1024u) std::memset(buffer,0,size);
    if (bytesRead) *bytesRead=static_cast<unsigned long>(got);
}
bool SupportsThreadSnapshot() {
    return mem::UseSjzCoord() && coordClient.SupportsThreadSnapshot();
}
bool QueryThreadSnapshot(std::uint32_t tid, void* threadHandle, void* snapshot, std::size_t size, unsigned long* win32Err) {
    if (win32Err) *win32Err = 0;
    if (!mem::UseSjzCoord() || !snapshot || size != sizeof(CL_THREAD_SNAPSHOT)) {
        if (win32Err) *win32Err = ERROR_NOT_SUPPORTED;
        return false;
    }
    if (threadHandle) return coordClient.QueryThreadSnapshotHandle(tid, static_cast<HANDLE>(threadHandle), *static_cast<CL_THREAD_SNAPSHOT*>(snapshot), win32Err);
    return coordClient.QueryThreadSnapshot(tid, *static_cast<CL_THREAD_SNAPSHOT*>(snapshot), win32Err);
}
}
