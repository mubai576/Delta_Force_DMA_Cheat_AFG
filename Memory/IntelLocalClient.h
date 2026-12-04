#pragma once

#include <Windows.h>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace intel_local {

struct ReadRequest {
    std::uint64_t address = 0;
    void* buffer = nullptr;
    std::size_t size = 0;
    std::size_t bytesRead = 0;
    bool ok = false;
};

struct ProcessState {
    std::uint64_t creationTime = 0;
    bool alive = false;
};

// The default implementation uses ordinary caller-owned Win32 handles. The
// interface also permits deterministic protocol/lifecycle tests without a driver.
class Transport {
public:
    virtual ~Transport() = default;
    virtual HANDLE OpenDevice(DWORD& error) = 0;
    virtual HANDLE OpenProcessForRead(std::uint32_t pid, DWORD& error) = 0;
    virtual bool QueryProcess(HANDLE process, ProcessState& state, DWORD& error) = 0;
    virtual bool Ioctl(HANDLE device, DWORD code, const void* input,
        DWORD inputBytes, void* output, DWORD outputBytes,
        DWORD& returnedBytes, DWORD& error) = 0;
    virtual void WaitForBackend(DWORD milliseconds) { ::Sleep(milliseconds); }
    virtual void Close(HANDLE handle) = 0;
};

class Client {
public:
    // This bound limits work and validates sizes; transfers are staged in at most
    // the driver's advertised MaxTransfer, rather than one allocation this large.
    static constexpr std::size_t MaxReadBytes = 64u * 1024u * 1024u;

    Client();
    explicit Client(std::shared_ptr<Transport> transport);
    ~Client();
    Client(const Client&) = delete;
    Client& operator=(const Client&) = delete;
    Client(Client&&) = delete;
    Client& operator=(Client&&) = delete;

    bool Open();
    void Close();
    bool BindProcess(std::uint32_t pid);
    bool Ready() const;
    bool Bound() const;
    std::uint64_t Identity() const;
    std::uint32_t ProcessId() const;
    DWORD LastError() const;

    // Only complete requests succeed. A failed request's validated output range
    // is zeroed and bytesRead is zero. Null, overflowing and oversized buffers
    // are rejected without touching the buffer. Callers own writable buffers and
    // must keep them alive and nonoverlapping throughout the operation.
    bool Read(std::uint64_t address, void* buffer, std::size_t size);
    void ReadBatch(std::vector<ReadRequest>& requests);

private:
    struct State;
    std::unique_ptr<State> state_;
};

} // namespace intel_local
