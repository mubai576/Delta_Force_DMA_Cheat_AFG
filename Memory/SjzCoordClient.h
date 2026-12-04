#pragma once

#include <Windows.h>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>
#include <atomic>

// 基于解密1203 的只读驱动 SJZCoordMemory 的本地内存后端。
// 该驱动只提供三个 IOCTL：QUERY_CAPS / BIND_PROCESS / READ_MEMORY，
// 且单次 READ_MEMORY 最大 COORD_MAX_READ_BYTES(0x10000)。批量读取在本层
// 用循环单读拼装，不假设内核支持 scatter。
namespace sjz_coord {

extern std::atomic<long long> g_coordReadIoctls; // 诊断：累计 READ_MEMORY IOCTL 次数

struct ReadRequest {
    std::uint64_t address = 0;
    void* buffer = nullptr;
    std::size_t size = 0;
    std::size_t bytesRead = 0;
    bool ok = false;
};

class Client {
public:
    // 单次驱动读取的硬上限（与 driver_protocol.h 的 COORD_MAX_READ_BYTES 一致）。
    static constexpr std::size_t MaxSingleRead = 0x10000u;
    // 本层允许的逻辑读取上限，与 IntelLocal 保持一致，超限直接拒绝。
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

    // 完整读取成功才返回 true；失败时把已验证输出区清零、bytesRead 归零。
    bool Read(std::uint64_t address, void* buffer, std::size_t size);
    void ReadBatch(std::vector<ReadRequest>& requests);

private:
    bool ParseCaps();
    bool ReadChunk(std::uint64_t address, void* buffer, std::size_t size);
    // 调用方必须已持 mutex_；用于避免 Bound()/Identity()/ProcessId() 递归加锁。
    bool BoundLocked() const;

    mutable std::mutex mutex_;
    HANDLE device_ = INVALID_HANDLE_VALUE;
    std::uint32_t pid_ = 0;
    std::uint32_t creationTime_ = 0;
    std::uint64_t base_ = 0;
    std::uint64_t generation_ = 1;
    DWORD error_ = ERROR_SUCCESS;
};

} // namespace sjz_coord
