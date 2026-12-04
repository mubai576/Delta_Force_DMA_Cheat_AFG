#include "../Memory/IntelLocalClient.h"
#include "../Memory/IntelLocalProtocol.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <functional>
#include <future>
#include <iostream>
#include <limits>
#include <map>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace {

void Require(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

template<class T>
T Load(const unsigned char* data) {
    T result{};
    std::memcpy(&result, data, sizeof(result));
    return result;
}

template<class T>
void Store(unsigned char* data, const T& value) {
    std::memcpy(data, &value, sizeof(value));
}

unsigned char ExpectedByte(std::uint64_t address) {
    return static_cast<unsigned char>((address ^ (address >> 8) ^ 0xA7u) & 0xFFu);
}

bool AllZero(const std::vector<unsigned char>& data) {
    return std::all_of(data.begin(), data.end(), [](unsigned char value) { return value == 0; });
}

void CheckData(const std::vector<unsigned char>& data, std::uint64_t address) {
    for (std::size_t index = 0; index < data.size(); ++index) {
        Require(data[index] == ExpectedByte(address + index), "data assembled at wrong offset/address");
    }
}

class MockTransport final : public intel_local::Transport {
public:
    struct Process {
        std::uint32_t pid;
        intel_local::ProcessState state;
    };
    struct Packet {
        std::vector<INTEL_LOCAL_READ_REQUEST> requests;
        DWORD inputBytes;
        DWORD outputBytes;
    };

    INTEL_LOCAL_QUERY_REPLY query{ INTEL_LOCAL_PROTOCOL_VERSION,
        sizeof(INTEL_LOCAL_QUERY_REPLY), INTEL_LOCAL_CAP_READ_BATCH,
        INTEL_LOCAL_MAX_REQUESTS, INTEL_LOCAL_MAX_TRANSFER, 0 };
    DWORD queryBytes = sizeof(INTEL_LOCAL_QUERY_REPLY);
    INTEL_LOCAL_BACKEND_REPLY backendReply{ INTEL_LOCAL_PROTOCOL_VERSION,
        sizeof(INTEL_LOCAL_BACKEND_REPLY), INTEL_LOCAL_BACKEND_ACTIVE, 0, INTEL_LOCAL_BACKEND_INTEL_VMX, 8 };
    DWORD backendReplyBytes = sizeof(INTEL_LOCAL_BACKEND_REPLY);
    bool deviceFails = false;
    bool queryFails = false;
    bool backendQueryFails = false;
    bool processOpenFails = false;
    bool processQueryFails = false;
    bool bindFails = false;
    bool readFails = false;
    DWORD bindBytes = 0;
    std::size_t openCalls = 0;
    std::size_t processOpenCalls = 0;
    std::size_t backendQueryCalls = 0;
    std::size_t backendWaitCalls = 0;
    DWORD backendWaitMilliseconds = 0;
    std::size_t bindCalls = 0;
    std::size_t deviceCloseCalls = 0;
    std::size_t processCloseCalls = 0;
    HANDLE device = reinterpret_cast<HANDLE>(std::uintptr_t(0x1111));
    HANDLE boundProcess = nullptr;
    std::uint64_t epoch = 0x12345678ULL;
    std::uintptr_t nextProcessHandle = 0x2222;
    std::map<HANDLE, Process> processes;
    std::vector<Packet> packets;
    std::function<void(std::size_t, const Packet&, unsigned char*, DWORD&)> mutateBatch;
    std::function<void(std::size_t, MockTransport&)> afterBackendWait;

    HANDLE OpenDevice(DWORD& error) override {
        ++openCalls;
        error = deviceFails ? ERROR_FILE_NOT_FOUND : ERROR_SUCCESS;
        return deviceFails ? INVALID_HANDLE_VALUE : device;
    }

    HANDLE OpenProcessForRead(std::uint32_t pid, DWORD& error) override {
        ++processOpenCalls;
        error = processOpenFails ? ERROR_ACCESS_DENIED : ERROR_SUCCESS;
        if (processOpenFails) {
            return nullptr;
        }
        HANDLE handle = reinterpret_cast<HANDLE>(nextProcessHandle++);
        processes.emplace(handle, Process{ pid, { epoch++, true } });
        return handle;
    }

    bool QueryProcess(HANDLE process, intel_local::ProcessState& state, DWORD& error) override {
        const auto entry = processes.find(process);
        if (processQueryFails || entry == processes.end()) {
            state = {};
            error = ERROR_INVALID_HANDLE;
            return false;
        }
        state = entry->second.state;
        error = ERROR_SUCCESS;
        return true;
    }

    bool Ioctl(HANDLE actualDevice, DWORD code, const void* input, DWORD inputBytes,
        void* output, DWORD outputBytes, DWORD& returnedBytes, DWORD& error) override {
        Require(actualDevice == device, "unexpected device handle");
        error = ERROR_SUCCESS;
        returnedBytes = 0;
        if (code == INTEL_LOCAL_IOCTL_QUERY) {
            Require(input == nullptr && inputBytes == 0 && outputBytes == sizeof(query), "QUERY layout");
            if (queryFails) {
                error = ERROR_ACCESS_DENIED;
                return false;
            }
            std::memcpy(output, &query, sizeof(query));
            returnedBytes = queryBytes;
            return true;
        }
        if (code == INTEL_LOCAL_IOCTL_QUERY_BACKEND) {
            ++backendQueryCalls;
            Require(input == nullptr && inputBytes == 0 &&
                outputBytes == sizeof(INTEL_LOCAL_BACKEND_REPLY), "QUERY_BACKEND layout");
            if (backendQueryFails) {
                error = ERROR_DEVICE_NOT_CONNECTED;
                return false;
            }
            std::memcpy(output, &backendReply, sizeof(backendReply));
            returnedBytes = backendReplyBytes;
            return true;
        }
        if (code == INTEL_LOCAL_IOCTL_BIND) {
            ++bindCalls;
            Require(inputBytes == sizeof(INTEL_LOCAL_BIND_REQUEST) &&
                output == nullptr && outputBytes == 0, "BIND layout");
            INTEL_LOCAL_BIND_REQUEST request{};
            std::memcpy(&request, input, sizeof(request));
            Require(request.Version == INTEL_LOCAL_PROTOCOL_VERSION &&
                request.Reserved == 0, "BIND version/reserved");
            HANDLE candidate = reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(request.ProcessHandle));
            Require(processes.count(candidate) == 1, "BIND did not send caller-owned process handle");
            if (bindFails) {
                error = ERROR_ACCESS_DENIED;
                return false;
            }
            boundProcess = candidate;
            returnedBytes = bindBytes;
            return true;
        }
        Require(code == INTEL_LOCAL_IOCTL_READ_BATCH, "unknown IOCTL");
        Require(boundProcess != nullptr && processes.count(boundProcess) == 1,
            "READ_BATCH without live caller handle");
        const auto* source = static_cast<const unsigned char*>(input);
        const auto header = Load<INTEL_LOCAL_BATCH_HEADER>(source);
        Require(header.Version == INTEL_LOCAL_PROTOCOL_VERSION && header.Count != 0 &&
            header.Count <= query.MaxRequests, "READ_BATCH header/limit");
        Require(inputBytes == sizeof(header) + header.Count * sizeof(INTEL_LOCAL_READ_REQUEST),
            "READ_BATCH input byte count");
        Packet packet{ {}, inputBytes, outputBytes };
        std::size_t dataBytes = 0;
        for (std::uint32_t index = 0; index < header.Count; ++index) {
            const auto request = Load<INTEL_LOCAL_READ_REQUEST>(source + sizeof(header) +
                index * sizeof(INTEL_LOCAL_READ_REQUEST));
            Require(request.Size != 0 && request.Reserved == 0, "READ_BATCH request/reserved");
            packet.requests.push_back(request);
            dataBytes += request.Size;
        }
        Require(outputBytes == sizeof(header) + header.Count * sizeof(INTEL_LOCAL_READ_RESULT) +
            dataBytes && outputBytes <= query.MaxTransfer, "READ_BATCH packed output bound");
        packets.push_back(packet);
        if (readFails) {
            error = ERROR_DEVICE_NOT_CONNECTED;
            return false;
        }
        auto* destination = static_cast<unsigned char*>(output);
        Store(destination, header);
        std::size_t dataOffset = sizeof(header) + header.Count * sizeof(INTEL_LOCAL_READ_RESULT);
        for (std::uint32_t index = 0; index < header.Count; ++index) {
            const auto& request = packet.requests[index];
            const INTEL_LOCAL_READ_RESULT result{ 0, request.Size };
            Store(destination + sizeof(header) + index * sizeof(result), result);
            for (std::uint32_t byte = 0; byte < request.Size; ++byte) {
                destination[dataOffset + byte] = ExpectedByte(request.Address + byte);
            }
            dataOffset += request.Size;
        }
        returnedBytes = outputBytes;
        if (mutateBatch) {
            mutateBatch(packets.size(), packet, destination, returnedBytes);
        }
        return true;
    }

    void WaitForBackend(DWORD milliseconds) override {
        ++backendWaitCalls;
        backendWaitMilliseconds += milliseconds;
        if (afterBackendWait) {
            afterBackendWait(backendWaitCalls, *this);
        }
    }

    void Close(HANDLE handle) override {
        if (handle == device) {
            ++deviceCloseCalls;
        } else {
            Require(processes.erase(handle) == 1, "process handle closed twice or not retained");
            ++processCloseCalls;
        }
    }
};

struct Fixture {
    std::shared_ptr<MockTransport> transport = std::make_shared<MockTransport>();
    intel_local::Client client{ transport };

    void Bind(std::uint32_t pid = 42) {
        Require(client.Open(), "fixture Open");
        Require(client.BindProcess(pid), "fixture BindProcess");
    }
};

void TestQueryValidation() {
    const std::vector<std::function<void(MockTransport&)>> mutations{
        [](MockTransport& value) { value.query.Version++; },
        [](MockTransport& value) { value.query.StructBytes++; },
        [](MockTransport& value) { value.query.Capabilities = 0; },
        [](MockTransport& value) { value.query.Capabilities = INTEL_LOCAL_CAP_READ_BATCH | 4u; },
        [](MockTransport& value) { value.query.MaxRequests = 0; },
        [](MockTransport& value) { value.query.MaxRequests = INTEL_LOCAL_MAX_REQUESTS + 1; },
        [](MockTransport& value) { value.query.MaxTransfer = 16; },
        [](MockTransport& value) { value.query.MaxTransfer = INTEL_LOCAL_MAX_TRANSFER + 1; },
        [](MockTransport& value) { value.query.Reserved = 1; },
        [](MockTransport& value) { value.queryBytes--; },
        [](MockTransport& value) { value.queryBytes++; }
    };
    for (const auto& mutate : mutations) {
        Fixture fixture;
        const auto identity = fixture.client.Identity();
        mutate(*fixture.transport);
        Require(!fixture.client.Open() && !fixture.client.Ready(), "invalid QUERY accepted");
        Require(fixture.client.LastError() == ERROR_INVALID_DATA, "QUERY error lost");
        Require(fixture.client.Identity() > identity && fixture.transport->deviceCloseCalls == 1,
            "failed QUERY retained identity/device");
        Require(fixture.transport->processOpenCalls == 0, "QUERY unexpectedly opened process");
    }
    Fixture failure;
    failure.transport->deviceFails = true;
    Require(!failure.client.Open() && failure.client.LastError() == ERROR_FILE_NOT_FOUND,
        "device open error lost");
    failure.transport->deviceFails = false;
    failure.transport->queryFails = true;
    Require(!failure.client.Open() && failure.client.LastError() == ERROR_ACCESS_DENIED,
        "QUERY IOCTL failure lost");
    Fixture minimum;
    minimum.transport->query.MaxTransfer = 17;
    minimum.transport->query.MaxRequests = 1;
    minimum.Bind();
    std::array<unsigned char, 3> data{};
    Require(minimum.client.Read(0x10000, data.data(), data.size()), "minimum valid limits rejected");
    Require(minimum.transport->packets.size() == 3, "minimum packet not split");
}

void TestBackendStatusNegotiation() {
    Fixture active;
    active.transport->query.Capabilities |= INTEL_LOCAL_CAP_BACKEND_STATUS;
    Require(active.client.Open(), "active backend status rejected");
    Require(active.client.Ready() && active.client.LastError() == ERROR_SUCCESS &&
        active.transport->backendQueryCalls == 1 && active.transport->backendWaitCalls == 0,
        "active backend status did not complete immediately");

    Fixture delayed;
    delayed.transport->query.Capabilities |= INTEL_LOCAL_CAP_BACKEND_STATUS;
    delayed.transport->backendReply.State = INTEL_LOCAL_BACKEND_STARTING;
    delayed.transport->backendReply.Status = static_cast<std::int32_t>(0x00000103u);
    delayed.transport->backendReply.CpuCount = 0;
    delayed.transport->afterBackendWait = [](std::size_t waits, MockTransport& transport) {
        if (waits == 2) {
            transport.backendReply.State = INTEL_LOCAL_BACKEND_ACTIVE;
            transport.backendReply.Status = 0;
            transport.backendReply.CpuCount = 12;
        }
    };
    Require(delayed.client.Open() && delayed.transport->backendQueryCalls == 3 &&
        delayed.transport->backendWaitCalls == 2 &&
        delayed.transport->backendWaitMilliseconds == 200,
        "delayed backend readiness was not polled with bounded intervals");

    Fixture failed;
    failed.transport->query.Capabilities |= INTEL_LOCAL_CAP_BACKEND_STATUS;
    failed.transport->backendReply.State = INTEL_LOCAL_BACKEND_FAILED;
    failed.transport->backendReply.Status = -1;
    failed.transport->backendReply.CpuCount = 0;
    Require(!failed.client.Open() && failed.client.LastError() == ERROR_GEN_FAILURE &&
        !failed.client.Ready(), "backend startup failure was not propagated");

    Fixture timeout;
    timeout.transport->query.Capabilities |= INTEL_LOCAL_CAP_BACKEND_STATUS;
    timeout.transport->backendReply.State = INTEL_LOCAL_BACKEND_STARTING;
    timeout.transport->backendReply.Status = static_cast<std::int32_t>(0x00000103u);
    timeout.transport->backendReply.CpuCount = 0;
    Require(!timeout.client.Open() && timeout.client.LastError() == ERROR_TIMEOUT &&
        timeout.transport->backendWaitCalls == 100 &&
        timeout.transport->backendWaitMilliseconds == 10000 &&
        timeout.transport->backendQueryCalls == 101,
        "timeout did not perform final status query after the 100th wait");

    const std::vector<std::function<void(MockTransport&)>> malformed{
        [](MockTransport& value) { value.backendReply.Version++; },
        [](MockTransport& value) { value.backendReply.StructBytes++; },
        [](MockTransport& value) { value.backendReply.Backend++; },
        [](MockTransport& value) { value.backendReply.State = 99; },
        [](MockTransport& value) { value.backendReply.State = INTEL_LOCAL_BACKEND_STARTING; },
        [](MockTransport& value) { value.backendReply.State = INTEL_LOCAL_BACKEND_STARTING;
            value.backendReply.Status = 0; },
        [](MockTransport& value) { value.backendReply.State = INTEL_LOCAL_BACKEND_STARTING;
            value.backendReply.Status = static_cast<std::int32_t>(0x00000103u);
            value.backendReply.CpuCount = 1; },
        [](MockTransport& value) { value.backendReply.State = INTEL_LOCAL_BACKEND_ACTIVE;
            value.backendReply.CpuCount = 0; },
        [](MockTransport& value) { value.backendReply.State = INTEL_LOCAL_BACKEND_ACTIVE;
            value.backendReply.CpuCount = 65; },
        [](MockTransport& value) { value.backendReply.State = INTEL_LOCAL_BACKEND_ACTIVE;
            value.backendReply.Status = 1; },
        [](MockTransport& value) { value.backendReply.State = INTEL_LOCAL_BACKEND_FAILED;
            value.backendReply.Status = 0; value.backendReply.CpuCount = 0; },
        [](MockTransport& value) { value.backendReply.State = INTEL_LOCAL_BACKEND_FAILED;
            value.backendReply.Status = -1; value.backendReply.CpuCount = 1; },
        [](MockTransport& value) { value.backendReply.State = INTEL_LOCAL_BACKEND_IDLE;
            value.backendReply.Status = 1; value.backendReply.CpuCount = 0; }
    };
    for (const auto& mutate : malformed) {
        Fixture fixture;
        fixture.transport->query.Capabilities |= INTEL_LOCAL_CAP_BACKEND_STATUS;
        mutate(*fixture.transport);
        Require(!fixture.client.Open() && fixture.client.LastError() == ERROR_INVALID_DATA &&
            !fixture.client.Ready(), "malformed backend status accepted");
    }
    Fixture shortReply;
    shortReply.transport->query.Capabilities |= INTEL_LOCAL_CAP_BACKEND_STATUS;
    shortReply.transport->backendReplyBytes--;
    Require(!shortReply.client.Open() && shortReply.client.LastError() == ERROR_INVALID_DATA,
        "short backend reply accepted");

    Fixture idle;
    idle.transport->query.Capabilities |= INTEL_LOCAL_CAP_BACKEND_STATUS;
    idle.transport->backendReply.State = INTEL_LOCAL_BACKEND_IDLE;
    idle.transport->backendReply.Status = static_cast<std::int32_t>(0xC00000A3u);
    idle.transport->backendReply.CpuCount = 0;
    Require(!idle.client.Open() && idle.client.LastError() == ERROR_NOT_READY,
        "idle backend was not reported as not ready");

    Fixture transportFailure;
    transportFailure.transport->query.Capabilities |= INTEL_LOCAL_CAP_BACKEND_STATUS;
    transportFailure.transport->backendQueryFails = true;
    Require(!transportFailure.client.Open() &&
        transportFailure.client.LastError() == ERROR_DEVICE_NOT_CONNECTED &&
        transportFailure.transport->deviceCloseCalls == 1,
        "QUERY_BACKEND Win32 failure was lost");

    Fixture legacy;
    legacy.transport->backendQueryFails = true;
    Require(legacy.client.Open() && legacy.transport->backendQueryCalls == 0,
        "legacy READ_BATCH-only backend unexpectedly queried status");
}

void TestHandleLifetimeAndIdentity() {
    Fixture fixture;
    auto identity = fixture.client.Identity();
    Require(fixture.client.Open() && fixture.client.Identity() > identity, "Open identity not advanced");
    identity = fixture.client.Identity();
    Require(fixture.client.Open() && fixture.client.Identity() == identity &&
        fixture.transport->openCalls == 1, "idempotent Open reset live session");
    Require(fixture.client.BindProcess(7), "initial bind");
    Require(fixture.client.Identity() > identity && fixture.client.ProcessId() == 7 &&
        fixture.client.Bound(), "bind identity/state");
    identity = fixture.client.Identity();
    HANDLE oldHandle = fixture.transport->boundProcess;
    Require(fixture.transport->processes.count(oldHandle) == 1, "process handle released after BIND");
    Require(fixture.client.BindProcess(7) && fixture.client.Identity() == identity &&
        fixture.transport->bindCalls == 1, "same live PID unnecessarily rebound");
    fixture.transport->processes.at(oldHandle).state.alive = false;
    Require(!fixture.client.Bound() && fixture.client.Identity() > identity &&
        fixture.client.ProcessId() == 0, "exited PID retained identity");
    identity = fixture.client.Identity();
    Require(fixture.client.BindProcess(7) && fixture.client.Identity() > identity,
        "reused PID did not establish new identity");
    Require(fixture.transport->boundProcess != oldHandle && fixture.transport->bindCalls == 2,
        "reused PID retained old process handle");
    identity = fixture.client.Identity();
    fixture.client.Close();
    Require(!fixture.client.Ready() && !fixture.client.Bound() && fixture.client.Identity() > identity,
        "Close retained session");
    Require(fixture.transport->processCloseCalls == 2 && fixture.transport->deviceCloseCalls == 1,
        "Close leaked handles");
    identity = fixture.client.Identity();
    fixture.Bind();
    Require(fixture.client.Identity() > identity, "reconnect recycled identity");
}

void TestBindFailureClearsOldProcess() {
    Fixture fixture;
    fixture.Bind();
    auto identity = fixture.client.Identity();
    fixture.transport->processOpenFails = true;
    Require(!fixture.client.BindProcess(43), "OpenProcess denial accepted");
    Require(fixture.client.LastError() == ERROR_ACCESS_DENIED &&
        fixture.client.Identity() > identity, "bind failure lost error/identity");
    Require(!fixture.client.Bound() && fixture.transport->processes.empty(), "failed rebind kept old process");
    std::vector<unsigned char> data(8, 0xCC);
    Require(!fixture.client.Read(0x10000, data.data(), data.size()) && AllZero(data),
        "read used old kernel bind after failed rebind");
    Require(fixture.transport->packets.empty(), "unbound read reached driver");
    fixture.transport->processOpenFails = false;
    fixture.transport->bindFails = true;
    Require(!fixture.client.BindProcess(44) && !fixture.client.Ready(), "failed BIND kept device session");
    Require(fixture.transport->processes.empty(), "failed BIND leaked caller handle");
    fixture.transport->bindFails = false;
    Require(fixture.client.Open(), "Open after failed BIND");
    fixture.transport->bindBytes = 1;
    Require(!fixture.client.BindProcess(45) && fixture.client.LastError() == ERROR_INVALID_DATA &&
        !fixture.client.Ready(), "BIND unexpected response accepted");
    fixture.transport->bindBytes = 0;
    Require(fixture.client.Open(), "Open after malformed BIND");
    fixture.transport->processQueryFails = true;
    Require(!fixture.client.BindProcess(46) && fixture.client.LastError() == ERROR_INVALID_HANDLE,
        "process identity query failure accepted/lost");
    Require(fixture.transport->processes.empty(), "identity query failure leaked process handle");
}

void TestCountAndTransferSplitting() {
    Fixture fixture;
    fixture.transport->query.MaxRequests = 2;
    fixture.transport->query.MaxTransfer = 52;
    fixture.Bind();
    std::vector<std::vector<unsigned char>> buffers(5, std::vector<unsigned char>(10, 0xCC));
    std::vector<intel_local::ReadRequest> requests;
    for (std::size_t index = 0; index < buffers.size(); ++index) {
        requests.push_back({ 0x10000 + index * 0x100, buffers[index].data(), buffers[index].size() });
    }
    fixture.client.ReadBatch(requests);
    Require(fixture.transport->packets.size() == 3, "MaxRequests did not split 5 items as 2/2/1");
    Require(fixture.transport->packets[0].requests.size() == 2 &&
        fixture.transport->packets[1].requests.size() == 2 &&
        fixture.transport->packets[2].requests.size() == 1, "incorrect request count split");
    for (std::size_t index = 0; index < requests.size(); ++index) {
        Require(requests[index].ok && requests[index].bytesRead == 10, "count-split request failed");
        CheckData(buffers[index], requests[index].address);
    }

    Fixture limited;
    limited.transport->query.MaxTransfer = 64;
    limited.Bind();
    std::vector<unsigned char> first(40, 0xCC), second(40, 0xCC), third(40, 0xCC);
    std::vector<intel_local::ReadRequest> limitedRequests{
        {0x10000, first.data(), first.size()}, {0x20000, second.data(), second.size()},
        {0x30000, third.data(), third.size()}
    };
    limited.client.ReadBatch(limitedRequests);
    Require(limited.transport->packets.size() >= 3, "MaxTransfer ignored packed metadata overhead");
    for (const auto& request : limitedRequests) {
        Require(request.ok && request.bytesRead == request.size, "transfer-split request failed");
    }
    CheckData(first, 0x10000);
    CheckData(second, 0x20000);
    CheckData(third, 0x30000);
}

void TestLargeRead() {
    Fixture fixture;
    fixture.Bind();
    const std::size_t payload = INTEL_LOCAL_MAX_TRANSFER - sizeof(INTEL_LOCAL_BATCH_HEADER) -
        sizeof(INTEL_LOCAL_READ_RESULT);
    std::vector<unsigned char> data(payload * 2 + 33, 0xCC);
    Require(fixture.client.Read(0x400000, data.data(), data.size()), "multi-MiB Read failed");
    Require(fixture.transport->packets.size() == 3, "large item not split into expected packets");
    Require(fixture.transport->packets[0].requests[0].Size == payload &&
        fixture.transport->packets[1].requests[0].Address == 0x400000 + payload &&
        fixture.transport->packets[2].requests[0].Size == 33, "large item chunk address/size");
    CheckData(data, 0x400000);
    fixture.transport->packets.clear();
    fixture.transport->mutateBatch = [](std::size_t call, const MockTransport::Packet&,
        unsigned char* bytes, DWORD&) {
        if (call == 2) {
            auto result = Load<INTEL_LOCAL_READ_RESULT>(bytes + sizeof(INTEL_LOCAL_BATCH_HEADER));
            result.BytesRead--;
            Store(bytes + sizeof(INTEL_LOCAL_BATCH_HEADER), result);
        }
    };
    std::fill(data.begin(), data.end(), 0xCC);
    Require(!fixture.client.Read(0x400000, data.data(), data.size()) && AllZero(data),
        "later chunk short read leaked prefix/stale data");
    Require(fixture.transport->packets.size() == 2 && fixture.client.Bound(),
        "short item continued or discarded good session");
}

void TestPartialItemsAndReservedSlots() {
    for (int mode = 0; mode != 3; ++mode) {
        Fixture fixture;
        fixture.Bind();
        fixture.transport->mutateBatch = [mode](std::size_t, const MockTransport::Packet&,
            unsigned char* bytes, DWORD&) {
            const std::size_t resultOffset = sizeof(INTEL_LOCAL_BATCH_HEADER) +
                sizeof(INTEL_LOCAL_READ_RESULT);
            INTEL_LOCAL_READ_RESULT result{ mode == 0 ? 0 : -1, mode == 1 ? 4u : 2u };
            Store(bytes + resultOffset, result);
        };
        std::vector<unsigned char> first(4, 0xCC), middle(4, 0xCC), last(4, 0xCC);
        std::vector<intel_local::ReadRequest> requests{
            {0x10000, first.data(), first.size()}, {0x20000, middle.data(), middle.size()},
            {0x30000, last.data(), last.size()}
        };
        fixture.client.ReadBatch(requests);
        Require(requests[0].ok && requests[0].bytesRead == 4 && requests[2].ok &&
            requests[2].bytesRead == 4, "failed item erased independent successes");
        Require(!requests[1].ok && requests[1].bytesRead == 0 && AllZero(middle),
            "short/status failure exposed partial item");
        CheckData(first, 0x10000);
        CheckData(last, 0x30000);
        Require(fixture.client.LastError() == ERROR_PARTIAL_COPY && fixture.client.Ready(),
            "item failure did not report partial copy");
    }
}

void TestMalformedPackets() {
    using Mutation = std::function<void(unsigned char*, DWORD&)>;
    const std::vector<Mutation> mutations{
        [](unsigned char*, DWORD& returned) { returned = 0; },
        [](unsigned char*, DWORD& returned) { returned--; },
        [](unsigned char*, DWORD& returned) { returned++; },
        [](unsigned char* bytes, DWORD&) {
            auto header = Load<INTEL_LOCAL_BATCH_HEADER>(bytes);
            header.Version++;
            Store(bytes, header);
        },
        [](unsigned char* bytes, DWORD&) {
            auto header = Load<INTEL_LOCAL_BATCH_HEADER>(bytes);
            header.Count++;
            Store(bytes, header);
        },
        [](unsigned char* bytes, DWORD&) {
            auto result = Load<INTEL_LOCAL_READ_RESULT>(bytes + sizeof(INTEL_LOCAL_BATCH_HEADER));
            result.BytesRead++;
            Store(bytes + sizeof(INTEL_LOCAL_BATCH_HEADER), result);
        }
    };
    for (const auto& mutate : mutations) {
        Fixture fixture;
        fixture.transport->query.MaxRequests = 1;
        fixture.Bind();
        const auto identity = fixture.client.Identity();
        fixture.transport->mutateBatch = [&mutate](std::size_t call, const MockTransport::Packet&,
            unsigned char* bytes, DWORD& returned) {
            if (call == 2) {
                mutate(bytes, returned);
            }
        };
        std::vector<unsigned char> first(8, 0xCC), second(8, 0xCC);
        std::vector<intel_local::ReadRequest> requests{
            {0x10000, first.data(), first.size()}, {0x20000, second.data(), second.size()}
        };
        fixture.client.ReadBatch(requests);
        Require(!requests[0].ok && !requests[1].ok && AllZero(first) && AllZero(second),
            "malformed later packet leaked earlier session data");
        Require(fixture.client.LastError() == ERROR_INVALID_DATA &&
            fixture.client.Identity() > identity && !fixture.client.Ready(),
            "malformed packet kept session/error/identity");
    }
}

void TestProcessChangesAndIoctlFailure() {
    for (int mode = 0; mode != 3; ++mode) {
        Fixture fixture;
        fixture.transport->query.MaxRequests = 1;
        fixture.Bind();
        const auto identity = fixture.client.Identity();
        fixture.transport->mutateBatch = [&fixture, mode](std::size_t call,
            const MockTransport::Packet&, unsigned char*, DWORD&) {
            if (call == 2) {
                if (mode == 0) {
                    fixture.transport->processes.at(fixture.transport->boundProcess).state.alive = false;
                } else if (mode == 1) {
                    fixture.transport->processes.at(fixture.transport->boundProcess).state.creationTime++;
                } else {
                    fixture.transport->processQueryFails = true;
                }
            }
        };
        std::vector<unsigned char> first(8, 0xCC), second(8, 0xCC);
        std::vector<intel_local::ReadRequest> requests{
            {0x10000, first.data(), first.size()}, {0x20000, second.data(), second.size()}
        };
        fixture.client.ReadBatch(requests);
        Require(!requests[0].ok && !requests[1].ok && AllZero(first) && AllZero(second),
            "identity change during batch exposed mixed session data");
        Require(fixture.client.Identity() > identity && !fixture.client.Bound(),
            "identity change kept bound process");
    }
    Fixture failure;
    failure.Bind();
    auto identity = failure.client.Identity();
    failure.transport->readFails = true;
    std::vector<unsigned char> data(16, 0xCC);
    Require(!failure.client.Read(0x10000, data.data(), data.size()) && AllZero(data),
        "failed IOCTL exposed output");
    Require(failure.client.LastError() == ERROR_DEVICE_NOT_CONNECTED &&
        failure.client.Identity() > identity && !failure.client.Ready(),
        "failed IOCTL kept session/error");
}

void TestInvalidInput() {
    Fixture fixture;
    fixture.Bind();
    std::vector<unsigned char> data(16, 0xCC);
    for (const std::uint64_t address : { 0ULL, 0xFFFFULL, 0x800000000000ULL, ~0ULL,
        0x7FFFFFFFFFF8ULL }) {
        std::fill(data.begin(), data.end(), 0xCC);
        Require(!fixture.client.Read(address, data.data(), data.size()) && AllZero(data),
            "invalid source range reached transport or retained output");
    }
    Require(!fixture.client.Read(0x10000, nullptr, 16), "null buffer accepted");
    Require(!fixture.client.Read(0x10000, data.data(), 0), "zero-size read accepted");
    Require(!fixture.client.Read(0x10000, data.data(), intel_local::Client::MaxReadBytes + 1),
        "oversized read accepted or tried allocation");
    Require(!fixture.client.Read(0x10000,
        reinterpret_cast<void*>(std::uintptr_t(0x7FFFFFFFFFFFULL)), 16),
        "overflowing destination accepted");
    Require(!fixture.client.Read(0x10000, data.data(), (std::numeric_limits<std::size_t>::max)()),
        "size_t overflow accepted");
    Require(fixture.transport->packets.empty(), "invalid input reached driver");
    std::vector<intel_local::ReadRequest> empty;
    fixture.client.ReadBatch(empty);
    Require(fixture.transport->packets.empty(), "empty batch reached driver");
    std::vector<unsigned char> valid(16, 0xCC);
    std::vector<intel_local::ReadRequest> mixed{
        {0, data.data(), data.size()}, {0x10000, valid.data(), valid.size()}
    };
    fixture.client.ReadBatch(mixed);
    Require(!mixed[0].ok && mixed[1].ok && AllZero(data), "invalid item blocked independent valid item");
    CheckData(valid, 0x10000);
}

void TestConcurrentRebindIsSerialized() {
    Fixture fixture;
    fixture.transport->query.MaxTransfer = 64;
    fixture.Bind();
    const auto before = fixture.client.Identity();
    std::mutex mutex;
    std::condition_variable changed;
    bool reading = false;
    bool release = false;
    fixture.transport->mutateBatch = [&](std::size_t call, const MockTransport::Packet&,
        unsigned char*, DWORD&) {
        if (call == 1) {
            std::unique_lock<std::mutex> lock(mutex);
            reading = true;
            changed.notify_all();
            changed.wait(lock, [&] { return release; });
        }
    };
    std::vector<unsigned char> data(200, 0xCC);
    auto reader = std::async(std::launch::async, [&] {
        return fixture.client.Read(0x50000, data.data(), data.size());
    });
    {
        std::unique_lock<std::mutex> lock(mutex);
        Require(changed.wait_for(lock, std::chrono::seconds(5), [&] { return reading; }),
            "reader did not enter transport");
    }
    std::promise<void> rebindStarted;
    auto started = rebindStarted.get_future();
    auto binder = std::async(std::launch::async, [&] {
        rebindStarted.set_value();
        return fixture.client.BindProcess(99);
    });
    started.wait();
    const bool blocked = binder.wait_for(std::chrono::milliseconds(50)) == std::future_status::timeout;
    {
        std::lock_guard<std::mutex> lock(mutex);
        release = true;
    }
    changed.notify_all();
    const bool readOk = reader.get();
    const bool bindOk = binder.get();
    Require(blocked, "rebind interleaved inside multi-packet read");
    Require(readOk && bindOk, "serialized read/rebind failed");
    Require(fixture.transport->packets.size() > 1 && fixture.client.ProcessId() == 99 &&
        fixture.client.Identity() > before, "serialized rebind identity/state");
    CheckData(data, 0x50000);
}

} // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests{
        {"QUERY ABI/capability/limit rejection", TestQueryValidation},
        {"backend readiness status, bounded polling and legacy capability", TestBackendStatusNegotiation},
        {"handle lifetime, PID reuse and monotonic identity", TestHandleLifetimeAndIdentity},
        {"failed rebind clears caller and kernel session access", TestBindFailureClearsOldProcess},
        {"batch count and packed-transfer splitting", TestCountAndTransferSplitting},
        {"multi-MiB chunk assembly and later short-read zeroing", TestLargeRead},
        {"partial items preserve independent successes/data slots", TestPartialItemsAndReservedSlots},
        {"malformed packet rejection and session cleanup", TestMalformedPackets},
        {"process exit/identity change and IOCTL failure", TestProcessChangesAndIoctlFailure},
        {"address/size/output input validation", TestInvalidInput},
        {"concurrent rebind serialized over entire read", TestConcurrentRebindIsSerialized}
    };
    try {
        for (const auto& test : tests) {
            test.second();
            std::cout << "PASS: " << test.first << '\n';
        }
        std::cout << "PASS: IntelLocalClient " << tests.size() << " test groups; no driver loaded\n";
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
