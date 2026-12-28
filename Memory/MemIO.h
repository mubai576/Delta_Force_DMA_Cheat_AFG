#pragma once

// 兼容旧 VMM 物理模式的内存访问封装，维护进程 DTB、页转换缓存与逐页读取状态。
namespace MemIO
{
	void Init(void* hVmm);
	bool SetProcessId(unsigned __int32 ProcessId, unsigned __int64 NewDTB);
	void Clear();
	bool Read(unsigned __int64 Address, void* Buffer, unsigned __int32 Size, bool Cache);
	unsigned __int64 Vir2Phy(unsigned __int64 Address);
}
