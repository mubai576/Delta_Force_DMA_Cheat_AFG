#pragma once
#include "libs/vmmdll.h"
#include <cstddef>
#include <cstdint>

namespace mem {
// 后端选择与兼容读取入口；当前仅支持 ATK，通过 LeechCore/VMM 暴露批量虚拟读取。
// ATK is the only supported reader backend. It reaches the ATK kernel driver
// through MemProcFS/VMM (leechcore.dll + leechcore_device_atk.dll + ATK.dll)
// and exposes three connection modes via the LeechCore device spec:
// local named pipe, QUIC remote agent, and L2 Ethernet.
enum class ReaderBackend { Atk };

// Selected once, before worker threads start.
bool SelectBackend(ReaderBackend backend);

// Kept for legacy call sites; ATK always uses the VMM path, so this is false.
bool IsLocal();
// Always true for the ATK backend.
bool UseAtk();

bool ReaderReady();
std::uint64_t ReaderIdentity();
bool ReconnectProcess(const char* name);

// Preserve the caller's original DMA flags; dispatch to complete virtual reads
// through VMMDLL.
bool ReadCompat(std::uint64_t address, void* buffer, std::size_t size,
                std::uint64_t dmaFlags);
}  // namespace mem
