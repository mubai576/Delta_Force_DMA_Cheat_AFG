#include "MemIO.h"
#include "Mem.h"
#include <shared_mutex>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <thread>
#include "libs/vmmdll.h"
#include <winternl.h>
// 旧物理模式兼容实现：按虚拟页转换并缓存页数据，供需要显式 DTB/页表遍历的读取路径使用。
static constexpr auto PAGE_SIZE = 0x1000;
static VMM_HANDLE hVmm = nullptr;
static unsigned __int32 ProcessId = 0;
static unsigned __int64 DTB = 0;

struct Page
{
    std::mutex Mutex;
    void* Data = nullptr;
};

static std::shared_mutex PageMutex;
static std::vector<Page*> Pages;

static std::shared_mutex ThreadsMutex;
static std::unordered_map<std::thread::id, std::unordered_map<unsigned __int64, Page*>> Threads;

// 保护DTBPages的独立锁
static std::shared_mutex DTBMutex;
static std::unordered_map<unsigned __int64, Page*> DTBPages;

struct PML4Entry {
    uint64_t present : 1;
    uint64_t read_write : 1;
    uint64_t user_supervisor : 1;
    uint64_t page_write_through : 1;
    uint64_t page_cache_disable : 1;
    uint64_t accessed : 1;
    uint64_t ignored_1 : 1;
    uint64_t large_page : 1;
    uint64_t ignored_2 : 4;
    uint64_t address : 40;
    uint64_t ignored_3 : 11;
    uint64_t no_execute : 1;

    PML4Entry() { memset(this, 0, sizeof(PML4Entry)); }
    PML4Entry(unsigned __int64 Value) { memset(this, 0, sizeof(PML4Entry)); *(unsigned __int64*)this = Value; }
    unsigned __int64 GetAddress() const { return address << 12; }
};

struct VirtualAddress
{
    uint64_t Offset : 12;
    uint64_t PTIndex : 9;
    uint64_t PDIndex : 9;
    uint64_t PDPTIndex : 9;
    uint64_t PML4Index : 9;
    uint64_t Reserved : 16;
    VirtualAddress() { memset(this, 0, sizeof(VirtualAddress)); }
    VirtualAddress(unsigned __int64 Value) { memset(this, 0, sizeof(VirtualAddress)); *(unsigned __int64*)this = Value; }
};

Page* GetPage()
{
    std::shared_lock<std::shared_mutex> sharedLock(PageMutex);
    for (auto& Page : Pages) {
        if (Page->Mutex.try_lock()) {
            sharedLock.unlock();
            return Page;
        }
    }
    sharedLock.unlock();
    auto NewPage = new Page();
    NewPage->Mutex.lock();
    NewPage->Data = malloc(PAGE_SIZE);
    std::unique_lock<std::shared_mutex> uniqueLock(PageMutex);
    Pages.push_back(NewPage);
    return NewPage;
}

void FreePage(Page* Page)
{
    Page->Mutex.unlock();
}

void MemIO::Init(void* hVmm_)
{
    ::hVmm = (VMM_HANDLE)hVmm_;
}

bool MemIO::SetProcessId(unsigned __int32 ProcessId_, unsigned __int64 NewDTB)
{
    // 独占DTB页表和物理地址转换锁，避免中间态
    std::unique_lock<std::shared_mutex> dtbLock(DTBMutex);

    ::ProcessId = ProcessId_;

    // 遍历删除
    for (auto it = DTBPages.begin(); it != DTBPages.end(); ) {
        FreePage(it->second);
        it = DTBPages.erase(it);
    }
    DTBPages.clear();

    DTBPages[NewDTB] = GetPage();
    if (!mem::ReadPhysical(
            NewDTB, DTBPages[NewDTB]->Data, PAGE_SIZE)) {
        FreePage(DTBPages[NewDTB]);
        DTBPages.erase(NewDTB);
        return false;
    }

    unsigned __int64* Buffer = (unsigned __int64*)DTBPages[NewDTB]->Data;
    for (unsigned __int64 i = 0; i < PAGE_SIZE / 0x8; ++i) {
        PML4Entry PML4E = Buffer[i];
        if (PML4E.present) {
            const unsigned __int64 entryAddress = PML4E.GetAddress();
            if (DTBPages.find(entryAddress) != DTBPages.end()) continue;
            Page* entryPage = GetPage();
            if (!mem::ReadPhysical(
                    entryAddress, entryPage->Data, PAGE_SIZE)) {
                FreePage(entryPage);
                for (auto it = DTBPages.begin(); it != DTBPages.end(); ) {
                    FreePage(it->second);
                    it = DTBPages.erase(it);
                }
                return false;
            }
            DTBPages[entryAddress] = entryPage;
        }
    }
    DTB = NewDTB;
    return true;
}

// 清理当前线程的缓存
void MemIO::Clear()
{
    std::unique_lock<std::shared_mutex> uniqueLock(ThreadsMutex);
    auto it = Threads.find(std::this_thread::get_id());
    if (it != Threads.end()) {
        for (auto& Cache : it->second)
            FreePage(Cache.second);
        it->second.clear();
    }
}

unsigned __int64 MemIO::Vir2Phy(unsigned __int64 Address)
{
    VirtualAddress VA(Address);

    auto ReadPage = [](unsigned __int64 Address)
        {
            // 第一次只读
            {
                std::shared_lock<std::shared_mutex> readLock(DTBMutex);
                auto it = DTBPages.find(Address);
                if (it != DTBPages.end()) {
                    return (unsigned __int64*)it->second->Data;
                }
            }
            // 没找到，写锁
            {
                std::unique_lock<std::shared_mutex> writeLock(DTBMutex);
                auto it = DTBPages.find(Address);
                if (it == DTBPages.end()) {
                    Page* page = GetPage();
                    if (!mem::ReadPhysical(Address, page->Data, PAGE_SIZE)) {
                        FreePage(page);
                        return static_cast<unsigned __int64*>(nullptr);
                    }
                    DTBPages[Address] = page;
                    return (unsigned __int64*)page->Data;
                }
                return (unsigned __int64*)it->second->Data;
            }
        };

    // 提前加phyLock，ReadPage做锁保护
    unsigned __int64* pml4Page = ReadPage(DTB);
    if (!pml4Page) return 0;
    PML4Entry PML4 = pml4Page[VA.PML4Index];
    if (!PML4.present) return 0;

    unsigned __int64* pdptPage = ReadPage(PML4.GetAddress());
    if (!pdptPage) return 0;
    PML4Entry PDPT = pdptPage[VA.PDPTIndex];
    if (!PDPT.present) return 0;
    if (PDPT.large_page)
        return (PDPT.GetAddress() & ~((1ULL << 30) - 1)) + (Address & ((1ULL << 30) - 1));

    unsigned __int64* pdPage = ReadPage(PDPT.GetAddress());
    if (!pdPage) return 0;
    PML4Entry PD = pdPage[VA.PDIndex];
    if (!PD.present) return 0;
    if (PD.large_page)
        return (PD.GetAddress() & ~((1ULL << 21) - 1)) + (Address & ((1ULL << 21) - 1));

    unsigned __int64* ptPage = ReadPage(PD.GetAddress());
    if (!ptPage) return 0;
    PML4Entry PT = ptPage[VA.PTIndex];
    if (!PT.present) return 0;

    return PT.GetAddress() + VA.Offset;
}
