#include "SjzCoordClient.h"

#include <cstring>
#include <utility>

// 直接采用解密1203 工程发布的驱动协议 ABI，避免魔法数字漂移。
// 该头文件位于解密1203\src，构建时通过 AdditionalIncludeDirectories 引入。
#include "driver_protocol.h"

namespace sjz_coord {
std::atomic<long long> g_coordReadIoctls{0};
namespace {

constexpr std::uint64_t MinUserAddress = 0x10000ULL;
constexpr std::uint64_t MaxUserAddress = 0x7FFFFFFFFFFFULL;

bool ValidHandle(HANDLE handle) {
    return handle != nullptr && handle != INVALID_HANDLE_VALUE;
}

DWORD FailureCode(DWORD error) {
    return error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error;
}

bool ValidRange(std::uint64_t address, std::size_t size) {
    return size != 0 && size <= Client::MaxReadBytes &&
        address >= MinUserAddress && address <= MaxUserAddress &&
        size - 1 <= MaxUserAddress - address;
}

bool ValidOutput(const ReadRequest& request) {
    return request.buffer != nullptr && ValidRange(
        static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(request.buffer)),
        request.size);
}

void ClearOutput(ReadRequest& request) {
    if (ValidOutput(request)) {
        std::memset(request.buffer, 0, request.size);
    }
    request.bytesRead = 0;
    request.ok = false;
}

bool QueryCreationTime(std::uint32_t pid, std::uint32_t& creationTime) {
    creationTime = 0;
    HANDLE process = ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!ValidHandle(process)) return false;
    FILETIME creation{}, exitTime{}, kernel{}, user{};
    const bool ok = ::GetProcessTimes(process, &creation, &exitTime, &kernel, &user) != FALSE;
    ::CloseHandle(process);
    if (!ok) return false;
    creationTime = creation.dwLowDateTime;
    return true;
}

} // namespace

Client::~Client() {
    Close();
}

bool Client::ParseCaps() {
    COORD_CAPABILITIES caps{};
    DWORD returned = 0;
    if (!::DeviceIoControl(device_, COORD_IOCTL_QUERY_CAPS, nullptr, 0,
                           &caps, sizeof(caps), &returned, nullptr)) {
        error_ = ::GetLastError();
        return false;
    }
    if (returned != sizeof(caps) || caps.Version != COORD_PROTOCOL_VERSION ||
        (caps.Features & COORD_FEATURE_TARGET_READ) == 0) {
        error_ = ERROR_REVISION_MISMATCH;
        return false;
    }
    return true;
}

bool Client::Open() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (ValidHandle(device_)) {
        error_ = ERROR_SUCCESS;
        return true;
    }
    device_ = ::CreateFileW(L"\\\\.\\SJZCoordMemory", GENERIC_READ,
                            FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (!ValidHandle(device_)) {
        device_ = INVALID_HANDLE_VALUE;
        error_ = ::GetLastError();
        return false;
    }
    if (!ParseCaps()) {
        ::CloseHandle(device_);
        device_ = INVALID_HANDLE_VALUE;
        return false;
    }
    error_ = ERROR_SUCCESS;
    return true;
}

void Client::Close() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (ValidHandle(device_)) {
        ::CloseHandle(device_);
    }
    device_ = INVALID_HANDLE_VALUE;
    pid_ = 0;
    creationTime_ = 0;
    base_ = 0;
}

bool Client::BindProcess(std::uint32_t pid) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (pid != 0 && pid == pid_ && BoundLocked()) {
        error_ = ERROR_SUCCESS;
        return true;
    }
    if (!ValidHandle(device_) || pid == 0) {
        error_ = pid == 0 ? ERROR_INVALID_PARAMETER : ERROR_NOT_READY;
        return false;
    }
    std::uint32_t creationTime = 0;
    if (!QueryCreationTime(pid, creationTime)) {
        error_ = ::GetLastError();
        return false;
    }
    COORD_BIND_REQUEST bind{COORD_PROTOCOL_VERSION, pid};
    DWORD returned = 0;
    if (!::DeviceIoControl(device_, COORD_IOCTL_BIND_PROCESS, &bind, sizeof(bind),
                           nullptr, 0, &returned, nullptr)) {
        error_ = ::GetLastError();
        return false;
    }
    pid_ = pid;
    creationTime_ = creationTime;
    ++generation_;
    if (generation_ == 0) ++generation_;
    error_ = ERROR_SUCCESS;
    return true;
}

bool Client::Ready() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return ValidHandle(device_);
}

bool Client::Bound() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return BoundLocked();
}

bool Client::BoundLocked() const {
    if (!ValidHandle(device_) || pid_ == 0) return false;
    std::uint32_t creationTime = 0;
    if (!QueryCreationTime(pid_, creationTime) || creationTime != creationTime_) {
        return false;
    }
    return true;
}

std::uint64_t Client::Identity() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!BoundLocked()) return 0;
    return generation_;
}

std::uint32_t Client::ProcessId() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return BoundLocked() ? pid_ : 0;
}

DWORD Client::LastError() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return error_;
}

bool Client::ReadChunk(std::uint64_t address, void* buffer, std::size_t size) {
    // 调用方已持锁并校验 pid_/device_。
    if (size == 0 || size > MaxSingleRead) return false;
    COORD_READ_REQUEST request{COORD_PROTOCOL_VERSION, pid_, address,
                               static_cast<std::uint32_t>(size), 0};
    DWORD returned = 0;
    g_coordReadIoctls.fetch_add(1, std::memory_order_relaxed);
    return ::DeviceIoControl(device_, COORD_IOCTL_READ_MEMORY, &request, sizeof(request),
                             buffer, static_cast<DWORD>(size), &returned, nullptr) != FALSE &&
           returned == size;
}

bool Client::Read(std::uint64_t address, void* buffer, std::size_t size) {
    ReadRequest request{address, buffer, size, 0, false};
    std::lock_guard<std::mutex> lock(mutex_);
    if (!ValidOutput(request) || !ValidRange(address, size)) {
        ClearOutput(request);
        error_ = ERROR_INVALID_PARAMETER;
        return false;
    }
    if (!BoundLocked()) {
        ClearOutput(request);
        error_ = ERROR_NOT_READY;
        return false;
    }
    std::size_t done = 0;
    auto* out = static_cast<unsigned char*>(buffer);
    while (done < size) {
        const std::size_t remain = size - done;
        const std::size_t step = remain < MaxSingleRead ? remain : MaxSingleRead;
        if (!ReadChunk(address + done, out + done, step)) {
            std::memset(buffer, 0, size);
            error_ = ::GetLastError() == ERROR_SUCCESS ? ERROR_PARTIAL_COPY : ::GetLastError();
            return false;
        }
        done += step;
    }
    error_ = ERROR_SUCCESS;
    return true;
}

void Client::ReadBatch(std::vector<ReadRequest>& requests) {
    std::lock_guard<std::mutex> lock(mutex_);
    const bool bound = BoundLocked();
    for (auto& request : requests) {
        ClearOutput(request);
        if (!ValidOutput(request) || !ValidRange(request.address, request.size)) {
            continue;
        }
        if (!bound) continue;
        std::size_t done = 0;
        auto* out = static_cast<unsigned char*>(request.buffer);
        bool complete = true;
        while (done < request.size) {
            const std::size_t remain = request.size - done;
            const std::size_t step = remain < MaxSingleRead ? remain : MaxSingleRead;
            if (!ReadChunk(request.address + done, out + done, step)) {
                complete = false;
                break;
            }
            done += step;
        }
        if (complete && done == request.size) {
            request.ok = true;
            request.bytesRead = request.size;
        } else {
            ClearOutput(request);
        }
    }
    error_ = ERROR_SUCCESS;
}

} // namespace sjz_coord
