#include "Mem.h"

#include <atomic>
#include <cstdint>

// 后端选择与兼容读取入口：连接建立后不允许切换后端，避免散射句柄被错误解释。
namespace {
std::atomic<mem::ReaderBackend> selected{mem::ReaderBackend::Atk};
}  // namespace

namespace mem {

bool SelectBackend(ReaderBackend backend) {
    // Switching live worker/scatter backends would reinterpret opaque handles.
    if (DmaData::vHandle) return backend == selected.load();
    selected.store(backend);
    return true;
}

bool IsLocal() { return false; }

bool UseAtk() { return selected.load() == ReaderBackend::Atk; }

bool ReaderReady() { return DmaData::vHandle != nullptr; }

std::uint64_t ReaderIdentity() {
    return static_cast<std::uint64_t>(
        reinterpret_cast<std::uintptr_t>(DmaData::vHandle));
}

bool ReconnectProcess(const char* name) {
    RefreshConfigSetALL();
    DmaData::PID = Get_Process_Id(name);
    Baseaddr = Get_Moduleaddr(DmaData::vHandle, DmaData::PID, name);
    return DmaData::PID > 0 && Baseaddr != 0 && ReaderReady();
}

bool ReadCompat(std::uint64_t address, void* buffer, std::size_t size,
                std::uint64_t dmaFlags) {
    if (size > 0xFFFFFFFFULL) return false;
    return VMMDLL_MemReadEx(DmaData::vHandle, DmaData::PID, address,
                            static_cast<PBYTE>(buffer),
                            static_cast<DWORD>(size), nullptr, dmaFlags) != FALSE;
}

}  // namespace mem
