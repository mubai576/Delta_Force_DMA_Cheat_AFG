#include "IntelLocalClient.h"
#include "IntelLocalProtocol.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <limits>
#include <mutex>
#include <new>
#include <utility>

namespace intel_local {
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
        static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(request.buffer)), request.size);
}

void ClearOutput(ReadRequest& request) {
    if (ValidOutput(request)) {
        std::memset(request.buffer, 0, request.size);
    }
    request.bytesRead = 0;
    request.ok = false;
}

class Win32Transport final : public Transport {
public:
    HANDLE OpenDevice(DWORD& error) override {
        HANDLE handle = ::CreateFileW(INTEL_LOCAL_DEVICE_PATH, GENERIC_READ,
            FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL, nullptr);
        error = ValidHandle(handle) ? ERROR_SUCCESS : ::GetLastError();
        return handle;
    }

    HANDLE OpenProcessForRead(std::uint32_t pid, DWORD& error) override {
        HANDLE handle = ::OpenProcess(
            PROCESS_VM_READ | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        error = ValidHandle(handle) ? ERROR_SUCCESS : ::GetLastError();
        return handle;
    }

    bool QueryProcess(HANDLE process, ProcessState& state, DWORD& error) override {
        DWORD exitCode = 0;
        FILETIME creation{}, exit{}, kernel{}, user{};
        if (!::GetExitCodeProcess(process, &exitCode) ||
            !::GetProcessTimes(process, &creation, &exit, &kernel, &user)) {
            error = ::GetLastError();
            state = {};
            return false;
        }
        state.creationTime = (static_cast<std::uint64_t>(creation.dwHighDateTime) << 32) |
            creation.dwLowDateTime;
        state.alive = exitCode == STILL_ACTIVE &&
            exit.dwHighDateTime == 0 && exit.dwLowDateTime == 0;
        error = ERROR_SUCCESS;
        return true;
    }

    bool Ioctl(HANDLE device, DWORD code, const void* input, DWORD inputBytes,
        void* output, DWORD outputBytes, DWORD& returnedBytes, DWORD& error) override {
        returnedBytes = 0;
        const BOOL success = ::DeviceIoControl(device, code,
            const_cast<void*>(input), inputBytes, output, outputBytes,
            &returnedBytes, nullptr);
        error = success ? ERROR_SUCCESS : ::GetLastError();
        return success != FALSE;
    }

    void Close(HANDLE handle) override {
        if (ValidHandle(handle)) {
            ::CloseHandle(handle);
        }
    }
};

} // namespace

struct Client::State {
    explicit State(std::shared_ptr<Transport> implementation)
        : transport(std::move(implementation)) {}

    struct Chunk {
        std::size_t index;
        std::size_t offset;
        std::uint32_t size;
    };

    mutable std::mutex mutex;
    std::shared_ptr<Transport> transport;
    HANDLE device = INVALID_HANDLE_VALUE;
    HANDLE process = nullptr;
    std::uint32_t pid = 0;
    std::uint64_t creationTime = 0;
    std::uint64_t generation = 1;
    std::uint32_t maxRequests = 0;
    std::uint32_t maxTransfer = 0;
    DWORD error = ERROR_SUCCESS;

    void AdvanceGeneration() {
        // Wrapping would require more lifecycle changes than can occur during a
        // process lifetime; reserve zero as an invalid external cache token.
        if (++generation == 0) {
            ++generation;
        }
    }

    void ClearProcess(DWORD reason) {
        if (ValidHandle(process)) {
            transport->Close(process);
        }
        process = nullptr;
        pid = 0;
        creationTime = 0;
        error = reason;
        AdvanceGeneration();
    }

    void Reset(DWORD reason) {
        if (ValidHandle(device)) {
            transport->Close(device);
        }
        device = INVALID_HANDLE_VALUE;
        maxRequests = 0;
        maxTransfer = 0;
        ClearProcess(reason);
    }

    bool ValidateBound() {
        if (!ValidHandle(device) || !ValidHandle(process)) {
            error = ERROR_NOT_READY;
            return false;
        }
        ProcessState observed{};
        DWORD queryError = ERROR_SUCCESS;
        if (!transport->QueryProcess(process, observed, queryError)) {
            ClearProcess(FailureCode(queryError));
            return false;
        }
        if (!observed.alive || observed.creationTime != creationTime) {
            ClearProcess(ERROR_PROCESS_ABORTED);
            return false;
        }
        return true;
    }

    void InvalidateRequests(ReadRequest* requests, std::size_t count) {
        for (std::size_t index = 0; index < count; ++index) {
            ClearOutput(requests[index]);
        }
    }

    void ReadRequests(ReadRequest* requests, std::size_t count) {
        DWORD operationError = ERROR_SUCCESS;
        bool anyValid = false;
        for (std::size_t index = 0; index < count; ++index) {
            auto& request = requests[index];
            ClearOutput(request);
            if (ValidOutput(request) && ValidRange(request.address, request.size)) {
                request.ok = true; // Internal eligibility until complete below.
                anyValid = true;
            } else {
                operationError = ERROR_INVALID_PARAMETER;
            }
        }
        if (!anyValid) {
            error = operationError;
            return;
        }
        if (!ValidateBound()) {
            InvalidateRequests(requests, count);
            return;
        }

        // All allocation is bounded by the validated device limits, independent
        // of caller item count or item size. The public mutex spans all chunks.
        std::vector<unsigned char> output;
        std::array<unsigned char, sizeof(INTEL_LOCAL_BATCH_HEADER) +
            INTEL_LOCAL_MAX_REQUESTS * sizeof(INTEL_LOCAL_READ_REQUEST)> input{};
        std::array<Chunk, INTEL_LOCAL_MAX_REQUESTS> chunks{};
        std::array<INTEL_LOCAL_READ_RESULT, INTEL_LOCAL_MAX_REQUESTS> results{};
        std::size_t nextIndex = 0;
        std::size_t nextOffset = 0;

        while (nextIndex < count) {
            std::size_t chunkCount = 0;
            std::size_t packedBytes = 0;
            while (nextIndex < count && chunkCount < maxRequests) {
                auto& request = requests[nextIndex];
                if (!request.ok) {
                    ++nextIndex;
                    nextOffset = 0;
                    continue;
                }
                const std::size_t overhead = sizeof(INTEL_LOCAL_BATCH_HEADER) +
                    (chunkCount + 1) * sizeof(INTEL_LOCAL_READ_RESULT);
                if (overhead + packedBytes >= maxTransfer) {
                    break;
                }
                const std::size_t available = maxTransfer - overhead - packedBytes;
                const std::size_t bytes = (std::min)(request.size - nextOffset, available);
                const auto size = static_cast<std::uint32_t>(bytes);
                chunks[chunkCount] = { nextIndex, nextOffset, size };
                const INTEL_LOCAL_READ_REQUEST wireRequest{
                    request.address + nextOffset, size, 0 };
                std::memcpy(input.data() + sizeof(INTEL_LOCAL_BATCH_HEADER) +
                    chunkCount * sizeof(wireRequest), &wireRequest, sizeof(wireRequest));
                ++chunkCount;
                packedBytes += bytes;
                nextOffset += bytes;
                if (nextOffset == request.size) {
                    ++nextIndex;
                    nextOffset = 0;
                }
            }
            if (chunkCount == 0) {
                // The loop may have skipped only ineligible/failed requests.
                continue;
            }
            const INTEL_LOCAL_BATCH_HEADER header{
                INTEL_LOCAL_PROTOCOL_VERSION, static_cast<std::uint32_t>(chunkCount) };
            std::memcpy(input.data(), &header, sizeof(header));
            const auto inputBytes = static_cast<DWORD>(sizeof(header) +
                chunkCount * sizeof(INTEL_LOCAL_READ_REQUEST));
            const auto outputBytes = static_cast<DWORD>(sizeof(header) +
                chunkCount * sizeof(INTEL_LOCAL_READ_RESULT) + packedBytes);
            try {
                // Small hot-path reads allocate only their actual packet size.
                output.resize(outputBytes);
            } catch (const std::bad_alloc&) {
                InvalidateRequests(requests, count);
                error = ERROR_NOT_ENOUGH_MEMORY;
                return;
            }
            std::fill(output.begin(), output.end(), 0);
            DWORD returned = 0;
            DWORD ioctlError = ERROR_SUCCESS;
            if (!transport->Ioctl(device, INTEL_LOCAL_IOCTL_READ_BATCH,
                input.data(), inputBytes, output.data(), outputBytes, returned, ioctlError)) {
                Reset(FailureCode(ioctlError));
                InvalidateRequests(requests, count);
                return;
            }
            INTEL_LOCAL_BATCH_HEADER reply{};
            if (returned != outputBytes) {
                Reset(ERROR_INVALID_DATA);
                InvalidateRequests(requests, count);
                return;
            }
            std::memcpy(&reply, output.data(), sizeof(reply));
            if (reply.Version != INTEL_LOCAL_PROTOCOL_VERSION || reply.Count != chunkCount) {
                Reset(ERROR_INVALID_DATA);
                InvalidateRequests(requests, count);
                return;
            }
            // Check every result before publishing any of this packet's data.
            for (std::size_t index = 0; index < chunkCount; ++index) {
                std::memcpy(&results[index], output.data() + sizeof(reply) +
                    index * sizeof(INTEL_LOCAL_READ_RESULT), sizeof(INTEL_LOCAL_READ_RESULT));
                if (results[index].BytesRead > chunks[index].size) {
                    Reset(ERROR_INVALID_DATA);
                    InvalidateRequests(requests, count);
                    return;
                }
            }
            if (!ValidateBound()) {
                InvalidateRequests(requests, count);
                return;
            }
            std::size_t dataOffset = sizeof(reply) +
                chunkCount * sizeof(INTEL_LOCAL_READ_RESULT);
            for (std::size_t index = 0; index < chunkCount; ++index) {
                const auto& chunk = chunks[index];
                const auto& result = results[index];
                auto& request = requests[chunk.index];
                if (request.ok && result.Status == 0 && result.BytesRead == chunk.size) {
                    std::memcpy(static_cast<unsigned char*>(request.buffer) + chunk.offset,
                        output.data() + dataOffset, chunk.size);
                    request.bytesRead += chunk.size;
                } else {
                    ClearOutput(request);
                    if (operationError == ERROR_SUCCESS) {
                        operationError = ERROR_PARTIAL_COPY;
                    }
                }
                // A failed item still owns its full requested data reservation.
                dataOffset += chunk.size;
            }
        }
        if (!ValidateBound()) {
            InvalidateRequests(requests, count);
            return;
        }
        for (std::size_t index = 0; index < count; ++index) {
            auto& request = requests[index];
            if (!request.ok || request.bytesRead != request.size) {
                ClearOutput(request);
            }
        }
        error = operationError;
    }
};

Client::Client() : Client(std::make_shared<Win32Transport>()) {}

Client::Client(std::shared_ptr<Transport> transport)
    : state_(std::make_unique<State>(transport ? std::move(transport) :
        std::make_shared<Win32Transport>())) {}

Client::~Client() {
    Close();
}

bool Client::Open() {
    std::lock_guard<std::mutex> lock(state_->mutex);
    if (ValidHandle(state_->device)) {
        state_->error = ERROR_SUCCESS;
        return true;
    }
    DWORD error = ERROR_SUCCESS;
    state_->device = state_->transport->OpenDevice(error);
    if (!ValidHandle(state_->device)) {
        state_->Reset(FailureCode(error));
        return false;
    }
    INTEL_LOCAL_QUERY_REPLY reply{};
    DWORD returned = 0;
    if (!state_->transport->Ioctl(state_->device, INTEL_LOCAL_IOCTL_QUERY,
        nullptr, 0, &reply, sizeof(reply), returned, error)) {
        state_->Reset(FailureCode(error));
        return false;
    }
    constexpr std::uint32_t minimumTransfer = sizeof(INTEL_LOCAL_BATCH_HEADER) +
        sizeof(INTEL_LOCAL_READ_RESULT) + 1;
    constexpr std::uint32_t supportedCapabilities =
        INTEL_LOCAL_CAP_READ_BATCH | INTEL_LOCAL_CAP_BACKEND_STATUS;
    if (returned != sizeof(reply) || reply.Version != INTEL_LOCAL_PROTOCOL_VERSION ||
        reply.StructBytes != sizeof(reply) || reply.Reserved != 0 ||
        (reply.Capabilities & INTEL_LOCAL_CAP_READ_BATCH) == 0 ||
        (reply.Capabilities & ~supportedCapabilities) != 0 || reply.MaxRequests == 0 ||
        reply.MaxRequests > INTEL_LOCAL_MAX_REQUESTS || reply.MaxTransfer < minimumTransfer ||
        reply.MaxTransfer > INTEL_LOCAL_MAX_TRANSFER) {
        state_->Reset(ERROR_INVALID_DATA);
        return false;
    }

    if ((reply.Capabilities & INTEL_LOCAL_CAP_BACKEND_STATUS) != 0) {
        constexpr DWORD waitIntervalMs = 100;
        constexpr DWORD maxWaits = 100;
        DWORD waits = 0;
        for (;;) {
            INTEL_LOCAL_BACKEND_REPLY backend{};
            DWORD backendReturned = 0;
            DWORD backendError = ERROR_SUCCESS;
            if (!state_->transport->Ioctl(state_->device,
                INTEL_LOCAL_IOCTL_QUERY_BACKEND, nullptr, 0, &backend,
                sizeof(backend), backendReturned, backendError)) {
                state_->Reset(FailureCode(backendError));
                return false;
            }
            if (backendReturned != sizeof(backend) ||
                backend.Version != INTEL_LOCAL_PROTOCOL_VERSION ||
                backend.StructBytes != sizeof(backend) ||
                backend.Backend != INTEL_LOCAL_BACKEND_INTEL_VMX) {
                state_->Reset(ERROR_INVALID_DATA);
                return false;
            }

            switch (backend.State) {
            case INTEL_LOCAL_BACKEND_IDLE:
                if (backend.Status != static_cast<std::int32_t>(0xC00000A3u) ||
                    backend.CpuCount != 0) {
                    state_->Reset(ERROR_INVALID_DATA);
                } else {
                    state_->Reset(ERROR_NOT_READY);
                }
                return false;
            case INTEL_LOCAL_BACKEND_STARTING:
                if (backend.Status != static_cast<std::int32_t>(0x00000103u) ||
                    backend.CpuCount != 0) {
                    state_->Reset(ERROR_INVALID_DATA);
                    return false;
                }
                if (waits == maxWaits) {
                    state_->Reset(ERROR_TIMEOUT);
                    return false;
                }
                state_->transport->WaitForBackend(waitIntervalMs);
                ++waits;
                break;
            case INTEL_LOCAL_BACKEND_ACTIVE:
                if (backend.Status != 0 || backend.CpuCount == 0 || backend.CpuCount > 64) {
                    state_->Reset(ERROR_INVALID_DATA);
                    return false;
                }
                state_->maxRequests = reply.MaxRequests;
                state_->maxTransfer = reply.MaxTransfer;
                state_->error = ERROR_SUCCESS;
                state_->AdvanceGeneration();
                return true;
            case INTEL_LOCAL_BACKEND_FAILED:
                if (backend.Status >= 0 || backend.CpuCount != 0) {
                    state_->Reset(ERROR_INVALID_DATA);
                } else {
                    state_->Reset(ERROR_GEN_FAILURE);
                }
                return false;
            default:
                state_->Reset(ERROR_INVALID_DATA);
                return false;
            }
        }
    }

    state_->maxRequests = reply.MaxRequests;
    state_->maxTransfer = reply.MaxTransfer;
    state_->error = ERROR_SUCCESS;
    state_->AdvanceGeneration();
    return true;
}

void Client::Close() {
    std::lock_guard<std::mutex> lock(state_->mutex);
    state_->Reset(ERROR_SUCCESS);
}

bool Client::BindProcess(std::uint32_t pid) {
    std::lock_guard<std::mutex> lock(state_->mutex);
    if (pid != 0 && pid == state_->pid && state_->ValidateBound()) {
        state_->error = ERROR_SUCCESS;
        return true;
    }
    state_->ClearProcess(ERROR_SUCCESS);
    if (!ValidHandle(state_->device) || pid == 0) {
        state_->error = pid == 0 ? ERROR_INVALID_PARAMETER : ERROR_NOT_READY;
        return false;
    }
    DWORD error = ERROR_SUCCESS;
    HANDLE process = state_->transport->OpenProcessForRead(pid, error);
    if (!ValidHandle(process)) {
        state_->error = FailureCode(error);
        return false;
    }
    ProcessState observed{};
    if (!state_->transport->QueryProcess(process, observed, error)) {
        state_->transport->Close(process);
        state_->error = FailureCode(error);
        return false;
    }
    if (!observed.alive) {
        state_->transport->Close(process);
        state_->error = ERROR_PROCESS_ABORTED;
        return false;
    }
    const INTEL_LOCAL_BIND_REQUEST request{ INTEL_LOCAL_PROTOCOL_VERSION, 0,
        static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(process)) };
    DWORD returned = 0;
    if (!state_->transport->Ioctl(state_->device, INTEL_LOCAL_IOCTL_BIND,
        &request, sizeof(request), nullptr, 0, returned, error)) {
        state_->transport->Close(process);
        state_->Reset(FailureCode(error));
        return false;
    }
    if (returned != 0) {
        state_->transport->Close(process);
        state_->Reset(ERROR_INVALID_DATA);
        return false;
    }
    state_->process = process;
    state_->pid = pid;
    state_->creationTime = observed.creationTime;
    state_->AdvanceGeneration();
    if (!state_->ValidateBound()) {
        return false;
    }
    state_->error = ERROR_SUCCESS;
    return true;
}

bool Client::Ready() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return ValidHandle(state_->device);
}

bool Client::Bound() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->ValidateBound();
}

std::uint64_t Client::Identity() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    if (ValidHandle(state_->process)) {
        state_->ValidateBound();
    }
    return state_->generation;
}

std::uint32_t Client::ProcessId() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->ValidateBound() ? state_->pid : 0;
}

DWORD Client::LastError() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->error;
}

bool Client::Read(std::uint64_t address, void* buffer, std::size_t size) {
    ReadRequest request{ address, buffer, size, 0, false };
    std::lock_guard<std::mutex> lock(state_->mutex);
    state_->ReadRequests(&request, 1);
    return request.ok;
}

void Client::ReadBatch(std::vector<ReadRequest>& requests) {
    std::lock_guard<std::mutex> lock(state_->mutex);
    state_->ReadRequests(requests.data(), requests.size());
}

} // namespace intel_local
