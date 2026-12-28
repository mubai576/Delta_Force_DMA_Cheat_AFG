#pragma once

#include "pch.h"
#include "MemIO.h"
#include "Backend.h"
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <shared_mutex>
// 旧读取层共享的 VMM 句柄、目标进程和 scatter 状态；新代码应优先通过 MemorySession 契约访问。
namespace DmaData
{
    inline VMM_HANDLE vHandle;

    inline HWND Hwnd;
    inline VMMDLL_SCATTER_HANDLE hS;
    inline VMMDLL_SCATTER_HANDLE hS1;

    inline HANDLE hProcess;
    inline int PID;
    inline bool 是CR3;
}
extern bool 主机鼠标控制中;
enum class e_registry_type
{
    none = REG_NONE,
    sz = REG_SZ,
    expand_sz = REG_EXPAND_SZ,
    binary = REG_BINARY,
    dword = REG_DWORD,
    dword_little_endian = REG_DWORD_LITTLE_ENDIAN,
    dword_big_endian = REG_DWORD_BIG_ENDIAN,
    link = REG_LINK,
    multi_sz = REG_MULTI_SZ,
    resource_list = REG_RESOURCE_LIST,
    full_resource_descriptor = REG_FULL_RESOURCE_DESCRIPTOR,
    resource_requirements_list = REG_RESOURCE_REQUIREMENTS_LIST,
    qword = REG_QWORD,
    qword_little_endian = REG_QWORD_LITTLE_ENDIAN
};

// 通过 VMM 查询远程 Windows 注册表值的兼容封装，用于获取系统版本等只读主机信息。
class c_registry
{
private:
public:
    c_registry()
    {
    }

    ~c_registry()
    {
    }

    std::string QueryValue(const char* path, e_registry_type type);
};

// 键盘/鼠标状态读取器：支持本地输入以及经远程内核状态轮询得到的按键位图。
class c_keys
{
private:
    struct RemoteKeyState {
        std::mutex mutex;
        uint8_t state_bitmap[64]{ };
        uint8_t previous_state_bitmap[256 / 8]{ };
        std::atomic<bool> stop{ false };
    };

    uint64_t gafAsyncKeyStateExport = 0;
    uint64_t gptCursorAsyncExport = 0;
    uint64_t win32kbase = 0;

    long mouse_positionx = 0;
    long mouse_positiony = 0;

    int win_logon_pid = 0;

    c_registry registry;
    std::shared_ptr<RemoteKeyState> remoteKeyState = std::make_shared<RemoteKeyState>();
    std::thread keyPollThread;

    void PublishKeyState(const uint8_t current[64]);
    void StartKeyPolling();

public:
    c_keys() = default;

    ~c_keys() {
        if (remoteKeyState) remoteKeyState->stop.store(true, std::memory_order_relaxed);
        if (keyPollThread.joinable()) keyPollThread.detach();
    }

    bool InitKeyboard();

    void UpdateKeys();
    void UpdateMousePosition();
    bool IsKeyDown(uint32_t virtual_key_code);

};
inline c_keys key;

// 旧 VMM/ATK 读取门面：保留现有采集和坐标解密调用所需的批量读取、模块地址与 scatter 接口。
namespace mem
{
    inline bool isCr3 = false;
    inline bool NewisCr3 = false;
    inline uint64_t Baseaddr = 0;
    // 逻辑读取统计：ThreadReadIoStats 只覆盖当前线程，GlobalReadIoStats
    // 汇总全部线程（含坐标解码调度与链式命令）。批次数是提交给后端的
    // scatter/single/chain 读次数，驱动内部再分片时不会在这里展开。
    struct ReadIoStats {
        uint64_t batches = 0;
        uint64_t items = 0;
        uint64_t bytes = 0;
    };
    ReadIoStats ThreadReadIoStats();
    ReadIoStats GlobalReadIoStats();
    void ResetThreadReadIoStats();
    void ResetGlobalReadIoStats();
    void NoteSingleRead(size_t bytes);
    void NoteBatchRead(uint64_t items, uint64_t bytes);
    VMM_HANDLE DMA_Initialize();
    bool SetFPGA();
    bool DMA_Init();
    int Get_Process_Id(const char* process_name);
    bool Read(uintptr_t address, void* buffer, size_t size);
    uint64_t Get_Moduleaddr(VMM_HANDLE Hvmm, int PID, const char* module_name);
    bool FixCr3();
    bool FixCr32();
    void ReadTArry(uint64_t Adr, int Count, uint64_t* actors);
    uint64_t FindSignature(const char* signature, uint64_t range_start, uint64_t range_end, int PID);
    void scatterClear(VMMDLL_SCATTER_HANDLE h);
    void scatterExec(VMMDLL_SCATTER_HANDLE h);
    VMMDLL_SCATTER_HANDLE scatterInit();
    //VMMDLL_SCATTER_HANDLE CreateScatterHandle();
    //void AddScatterReadRequest(VMMDLL_SCATTER_HANDLE handle, uint64_t address, void* buffer, size_t size);
    //void ExecuteReadScatter(VMMDLL_SCATTER_HANDLE handle, int pid = 0);
    void scatterDestroy(VMMDLL_SCATTER_HANDLE h);

    // [离散读] 一条本地批量读指令：所有 (addr,size) 打包进一次 READ_BATCH
    // （本地后端按单次 64K 上限自动分片，每条 IOCTL 只 attach 一次目标进程）。
    struct ReadSpec { uint64_t addr; void* buf; uint32_t size; };
    void ReadBatch(ReadSpec* specs, size_t count);
    // Same as ReadBatch but reports per-item completion; returns true only when
    // every valid item completed its full size. Used by the position block
    // prefetcher so failed blocks are not inserted into the cache.
    bool ReadBatchChecked(ReadSpec* specs, size_t count, bool* ok);
    void scatterPrep(VMMDLL_SCATTER_HANDLE h, uint64_t address, int size);
    void scatterRead(VMMDLL_SCATTER_HANDLE hS, QWORD va, DWORD cb, PBYTE pb, PDWORD pcbRead);
    uint64_t FindAddr(uint64_t addr);
    void RefreshConfigSet();
    void RefreshConfigSetALL();
    static std::unordered_map<uint64_t, uint64_t> valist;

    std::string RegistryQueryValue(std::string path, DWORD type);
    std::vector<int> GetPidList(std::string name);
    bool InitRemoteKeyDetection();
    bool IsValidPointer(uint64_t Ptr);

    template <typename T> T RAM(int PID, uint64_t addr)
    {
        T Novalue = {};
        VMMDLL_MemReadEx(DmaData::vHandle, PID, addr, (PBYTE)&Novalue, sizeof(T), 0, VMMDLL_FLAG_NOCACHE);
        NoteSingleRead(sizeof(T));
        return Novalue;
    }

    template <typename T>
    T Read(void* address)
    {
        T buffer{ };
        memset(&buffer, 0, sizeof(T));
        Read(reinterpret_cast<uint64_t>(address), reinterpret_cast<void*>(&buffer), sizeof(T));
        return buffer;
    }

    template <typename T>
    T Read(uint64_t address)
    {
        return Read<T>(reinterpret_cast<void*>(address));
    }

    template <typename T> T ReadEx(uint64_t addr)
    {
        T Novalue = {};

        if (isCr3)
        {
            uint64_t tmpaddr = FindAddr(addr);
            VMMDLL_MemRead(DmaData::vHandle,-1, tmpaddr, (PBYTE)&Novalue, sizeof(T));
            NoteSingleRead(sizeof(T));
            return Novalue;
        }

        VMMDLL_MemRead(DmaData::vHandle, DmaData::PID, addr, (PBYTE)&Novalue, sizeof(T));
        NoteSingleRead(sizeof(T));
        return Novalue;
    }

    template <typename T> T ReadExpid(uint64_t addr, int pid)
    {
        T Novalue = {};
        VMMDLL_MemRead(DmaData::vHandle, pid, addr, (PBYTE)&Novalue, sizeof(T));
        NoteSingleRead(sizeof(T));
        return Novalue;
    }

    bool Readdata(uint64_t addr, void* buffer, _In_ DWORD cb);

    template <typename TV>
    static TV scatterRead(VMMDLL_SCATTER_HANDLE h, uint64_t address, size_t size) {
        TV buffer{};
        DWORD bytesRead = 0;
        if (size>sizeof(buffer) || size>0xFFFFFFFFULL) return TV();
        return VMMDLL_Scatter_Read(h, address, size, (PBYTE)&buffer, &bytesRead) ? buffer : TV();
    };

}
