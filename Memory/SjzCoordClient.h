#pragma once

#include <Windows.h>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <shared_mutex>
#include <vector>
#include <atomic>

#include "coordlab_protocol.h"

// 本地读取后端：优先适配 1203 的 SJZCoordLab（0x8338/CL_* 协议），
// 设备不存在时回退旧 SJZCoordMemory（0x8337/COORD_* 协议）。
namespace sjz_coord {

extern std::atomic<long long> g_coordReadIoctls; // 累计 READ_MEMORY + READ_SCATTER IOCTL 次数
extern std::atomic<long long> g_scatterIoctls;   // 其中 READ_SCATTER IOCTL 次数
extern std::atomic<long long> g_coordReadBytes;  // 成功读取字节数（统计用）
extern std::atomic<int> g_scatterState;          // 0 未知 / 1 已启用 / 2 不支持或失败

struct ReadRequest {
    std::uint64_t address = 0;
    void* buffer = nullptr;
    std::size_t size = 0;
    std::size_t bytesRead = 0;
    bool ok = false;
};

class Client {
public:
    static constexpr std::size_t MaxSingleRead = 0x10000u;
    static constexpr std::size_t MaxReadBytes = 64u * 1024u * 1024u;

    Client() = default;
    ~Client();
    Client(const Client&) = delete;
    Client& operator=(const Client&) = delete;

    bool Open();
    void Close();
    bool BindProcess(std::uint32_t pid);
    bool Ready() const;
    bool Bound() const;
    std::uint64_t Identity() const;
    std::uint32_t ProcessId() const;
    DWORD LastError() const;

    bool Read(std::uint64_t address, void* buffer, std::size_t size);
    void ReadBatch(std::vector<ReadRequest>& requests);
    // Same as Read, but rejects a PID other than the one currently bound.
    bool ReadForPid(std::uint32_t pid, std::uint64_t address, void* buffer, std::size_t size);
    // True when the open device is SJZCoordLab and advertises READ_SCATTER.
    bool SupportsScatterRead() const;
    // True when the open device is SJZCoordLab and advertises THREAD_SNAPSHOT.
    bool SupportsThreadSnapshot() const;
    // XState snapshot of a thread's YMM15_hi (ACE shadow key probing).
    bool QueryThreadSnapshotHandle(std::uint32_t tid, HANDLE thread,
                                   CL_THREAD_SNAPSHOT& out,
                                   DWORD* win32_err = nullptr) const;
    bool QueryThreadSnapshot(std::uint32_t tid, CL_THREAD_SNAPSHOT& out,
                             DWORD* win32_err = nullptr) const;

private:
    enum class Backend { None, CoordLab, LegacyMemory };
    bool ParseCaps();
    bool ReadChunk(std::uint64_t address, void* buffer, std::size_t size);
    bool ReadLocked(std::uint64_t address, void* buffer, std::size_t size);
    bool ReadBatchScatterLocked(std::vector<ReadRequest>& requests);
    void ReadBatchSingleLocked(std::vector<ReadRequest>& requests);
    bool CanScatterLocked() const;
    bool BoundLocked(bool force = false) const;

    mutable std::shared_mutex mutex_;
    HANDLE device_ = INVALID_HANDLE_VALUE;
    Backend backend_ = Backend::None;
    CL_CAPABILITIES lab_caps_{};
    std::uint32_t pid_ = 0;
    std::uint32_t creationTime_ = 0;
    std::atomic<std::uint64_t> generation_{1};
    std::atomic<std::uint32_t> boundPid_{0};
    mutable std::atomic<ULONGLONG> lastValidated_{0};
    std::atomic<int> scatterState_{0}; // 0 unknown, 1 active, 2 unavailable
    std::atomic<DWORD> error_{ERROR_SUCCESS};
};

}  // namespace sjz_coord
