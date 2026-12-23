#pragma once
#include "libs/vmmdll.h"
#include <cstddef>
#include <cstdint>

namespace mem {
// Dma: leechcore/VMM FPGA 后端。IntelLocal: IntelLocalReader 驱动后端。
// SjzCoord: 解密1203 的 SJZCoordMemory 只读驱动后端（本地驱动类）。
enum class ReaderBackend { Dma, IntelLocal, SjzCoord, Atkf1 };
// Selected once, before worker threads start. DMA remains the default.
bool SelectBackend(ReaderBackend backend);
// IsLocal() 表示当前使用任意“本地驱动”后端（IntelLocal 或 SjzCoord），
// 用于统一走 Get_Process_Id/Get_Moduleaddr/Read/scatter/键盘 的本地路径。
bool IsLocal();
// UseSjzCoord() 在 IsLocal() 为真时区分具体走哪一个本地驱动。
bool UseSjzCoord();
// UseAtkf1() 为真时使用 ATKF1 驱动（经 LeechCore 设备适配器 + VMM）。
bool UseAtkf1();
bool InitializeLocal();
bool LocalDeviceReady();
void CloseLocal();
bool ReaderReady();
std::uint64_t ReaderIdentity();
unsigned long LocalError();
int LocalProcessId(const char* name);
std::uint64_t LocalModule(int pid,const char* name);
bool LocalReadForPid(int pid,std::uint64_t address,void* buffer,std::size_t size);
// SJZCoordLab THREAD_SNAPSHOT (XState YMM15_hi key probing for ACE shadow).
bool SupportsThreadSnapshot();
bool QueryThreadSnapshot(std::uint32_t tid,void* threadHandle,void* snapshot,std::size_t size,unsigned long* win32Err);
bool ReconnectProcess(const char* name);
// Preserve the caller's original DMA flags; dispatch to complete virtual reads
// on the local backend. This is used for legacy direct VMMDLL read call sites.
bool ReadCompat(std::uint64_t address,void* buffer,std::size_t size,std::uint64_t dmaFlags);
VMMDLL_SCATTER_HANDLE LocalScatterInit();
void LocalScatterClear(VMMDLL_SCATTER_HANDLE handle);
void LocalScatterExecute(VMMDLL_SCATTER_HANDLE handle);
void LocalScatterDestroy(VMMDLL_SCATTER_HANDLE handle);
void LocalScatterPrepare(VMMDLL_SCATTER_HANDLE handle,std::uint64_t address,int size);
void LocalScatterRead(VMMDLL_SCATTER_HANDLE handle,std::uint64_t address,unsigned long size,
                      unsigned char* buffer,unsigned long* bytesRead);
}
