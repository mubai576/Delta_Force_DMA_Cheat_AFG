#include "../Memory/IntelLocalClient.h"
#include "../Memory/IntelLocalProtocol.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

void Require(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

unsigned char ExpectedByte(std::uint64_t address) {
    return static_cast<unsigned char>((address ^ (address >> 8) ^ 0xA7u) & 0xFFu);
}

void FillExpected(std::uint64_t address, unsigned char* out, std::size_t size) {
    for (std::size_t i = 0; i < size; ++i) {
        out[i] = ExpectedByte(address + i);
    }
}

void CheckExpected(const std::vector<unsigned char>& data, std::uint64_t address) {
    for (std::size_t i = 0; i < data.size(); ++i) {
        Require(data[i] == ExpectedByte(address + i), "payload bytes mismatch");
    }
}

class MockTransport final : public intel_local::Transport {
public:
    struct ProcessRecord {
        std::uint32_t pid = 0;
        std::uint64_t creationTime = 0;
        bool alive = true;
    };

    HANDLE device = reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(0x1111));
    HANDLE nextProcess = reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(0x2000));

    bool deviceFails = false;
    bool testStatusFails = false;
    bool testStatusBadMarker = false;
    bool queryPlatformFails = false;
    bool processOpenFails = false;
    bool processQueryFails = false;
    bool processAlive = true;
    bool readFails = false;
    bool shortRead = false;
    bool batchUnsupported = false;
    std::uint64_t failAddress = 0;
    std::uint64_t shortReadAddress = 0; // 0 = every read
    std::map<std::wstring, std::uint64_t> modules;

    std::size_t openCalls = 0;
    std::size_t closeCalls = 0;
    std::size_t processOpenCalls = 0;
    std::size_t queryProcessCalls = 0;
    std::size_t testStatusCalls = 0;
    std::size_t platformCalls = 0;
    std::size_t readCalls = 0;
    std::size_t batchCalls = 0;
    std::size_t moduleCalls = 0;
    std::size_t batchEntriesSeen = 0;
    std::uint64_t creationCounter = 0x100;
    std::map<HANDLE, ProcessRecord> processes;
    std::wstring lastModuleName;
    HANDLE lastProcess = nullptr;

    void ResetCounters() {
        closeCalls = 0;
        processOpenCalls = 0;
        queryProcessCalls = 0;
        readCalls = 0;
        batchCalls = 0;
        moduleCalls = 0;
        batchEntriesSeen = 0;
    }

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
        const HANDLE handle = nextProcess;
        nextProcess = reinterpret_cast<HANDLE>(reinterpret_cast<std::uintptr_t>(nextProcess) + 1);
        processes[handle] = ProcessRecord{ pid, creationCounter += 7, processAlive };
        lastProcess = handle;
        return handle;
    }

    bool QueryProcess(HANDLE process, intel_local::ProcessState& state, DWORD& error) override {
        ++queryProcessCalls;
        const auto it = processes.find(process);
        if (processQueryFails || it == processes.end()) {
            state = {};
            error = ERROR_INVALID_HANDLE;
            return false;
        }
        state.creationTime = it->second.creationTime;
        state.alive = it->second.alive;
        error = ERROR_SUCCESS;
        return true;
    }

    bool Ioctl(HANDLE target, DWORD code, const void* input, DWORD inputBytes,
               void* output, DWORD outputBytes, DWORD& returnedBytes, DWORD& error) override {
        returnedBytes = 0;
        error = ERROR_SUCCESS;
        if (target != device) {
            error = ERROR_INVALID_HANDLE;
            return false;
        }
        if (code != VT_HOOK_IOCTL_REQUEST) {
            error = ERROR_INVALID_FUNCTION;
            return false;
        }
        if (!input || !output || inputBytes != VT_HOOK_REQUEST_SIZE ||
            outputBytes != VT_HOOK_REQUEST_SIZE) {
            error = ERROR_INVALID_PARAMETER;
            return false;
        }
        VT_HOOK_DEVICE_REQUEST req{};
        std::memcpy(&req, input, sizeof(req));
        const auto finish = [&](std::uint32_t status) {
            req.operationStatus = status;
            std::memcpy(output, &req, sizeof(req));
            returnedBytes = VT_HOOK_REQUEST_SIZE;
        };

        switch (req.operation) {
        case VT_HOOK_OP_TEST_STATUS:
            ++testStatusCalls;
            if (testStatusFails) {
                error = ERROR_ACCESS_DENIED;
                return false;
            }
            req.result = testStatusBadMarker ? 0x1234ULL : VT_HOOK_STATUS_MARKER;
            finish(VT_HOOK_STATUS_SUCCESS);
            return true;
        case VT_HOOK_OP_QUERY_PLATFORM:
            ++platformCalls;
            if (queryPlatformFails) {
                req.result = 0;
                finish(VT_HOOK_STATUS_NOT_SUPPORTED);
                return true;
            }
            req.result = VT_HOOK_PLATFORM_INTEL;
            finish(VT_HOOK_STATUS_SUCCESS);
            return true;
        case VT_HOOK_OP_READ:
            ++readCalls;
            HandleRead(req, finish);
            return true;
        case VT_HOOK_OP_READ_BATCH:
            ++batchCalls;
            if (batchUnsupported) {
                finish(VT_HOOK_STATUS_NOT_SUPPORTED);
                return true;
            }
            HandleBatch(req, finish);
            return true;
        case VT_HOOK_OP_GET_MODULE_BASE: {
            ++moduleCalls;
            std::wstring name;
            for (int i = 0; i < VT_HOOK_MAX_MODULE_CHARS && req.moduleName[i]; ++i) {
                name.push_back(static_cast<wchar_t>(req.moduleName[i]));
            }
            lastModuleName = name;
            const auto it = modules.find(name);
            if (it == modules.end()) {
                req.result = 0;
                finish(0xC0000034u /* STATUS_OBJECT_NAME_NOT_FOUND */);
            } else {
                req.result = it->second;
                finish(VT_HOOK_STATUS_SUCCESS);
            }
            return true;
        }
        default:
            finish(0xC0000010u /* STATUS_INVALID_DEVICE_REQUEST */);
            return true;
        }
    }

    void Close(HANDLE handle) override {
        ++closeCalls;
        if (handle == device) {
            return;
        }
        processes.erase(handle);
    }

private:
    template<class Finish>
    void HandleRead(VT_HOOK_DEVICE_REQUEST& req, Finish finish) {
        const bool addressValid = req.address >= 0x10000ULL &&
            req.length > 0 && req.length <= VT_HOOK_MAX_SINGLE_READ;
        if (!addressValid || readFails || req.processId == 0) {
            req.bytesTransferred = 0;
            finish(0xC000000Du /* STATUS_INVALID_PARAMETER */);
            return;
        }
        FillExpected(req.address, req.data, req.length);
        const bool makeShort = shortRead &&
            (shortReadAddress == 0 || shortReadAddress == req.address);
        if (makeShort) {
            req.bytesTransferred = req.length > 1 ? req.length - 1 : 0;
            finish(VT_HOOK_STATUS_SUCCESS);
            return;
        }
        req.bytesTransferred = req.length;
        finish(VT_HOOK_STATUS_SUCCESS);
    }

    template<class Finish>
    void HandleBatch(VT_HOOK_DEVICE_REQUEST& req, Finish finish) {
        std::uint32_t count = 0;
        std::memcpy(&count, req.data, sizeof(count));
        if (count == 0 || count > VT_HOOK_BATCH_MAX_ENTRIES) {
            finish(0xC000000Du /* STATUS_INVALID_PARAMETER */);
            return;
        }
        std::uint32_t okCount = 0;
        std::size_t maxUsed = VT_HOOK_BATCH_HDR + count * sizeof(VT_HOOK_BATCH_ENTRY);
        auto* entries = reinterpret_cast<VT_HOOK_BATCH_ENTRY*>(req.data + VT_HOOK_BATCH_HDR);
        for (std::uint32_t i = 0; i < count; ++i) {
            auto& e = entries[i];
            e.ok = 0;
            e.reserved = 0;
            const bool inBounds =
                e.outOffset >= VT_HOOK_BATCH_HDR + count * sizeof(VT_HOOK_BATCH_ENTRY) &&
                e.length > 0 &&
                static_cast<std::size_t>(e.outOffset) + e.length <= VT_HOOK_MAX_DATA;
            if (!inBounds || readFails || e.address == failAddress) {
                continue;
            }
            FillExpected(e.address, req.data + e.outOffset, e.length);
            e.ok = 1;
            ++okCount;
            maxUsed = (std::max)(maxUsed, static_cast<std::size_t>(e.outOffset) + e.length);
        }
        ++batchEntriesSeen;
        (void)batchEntriesSeen;
        std::memcpy(req.data + 4, &okCount, sizeof(okCount));
        req.bytesTransferred = static_cast<std::uint32_t>(maxUsed);
        finish(VT_HOOK_STATUS_SUCCESS);
    }
};

struct Fixture {
    std::shared_ptr<MockTransport> transport = std::make_shared<MockTransport>();
    std::unique_ptr<intel_local::Client> client;

    Fixture() {
        client = std::make_unique<intel_local::Client>(transport);
    }

    void OpenAndBind(std::uint32_t pid = 4242) {
        Require(client->Open(), "Open should succeed");
        Require(client->BindProcess(pid), "BindProcess should succeed");
        transport->ResetCounters();
    }
};

void TestOpenHandshake() {
    Fixture f;
    Require(f.client->Open(), "open with good marker");
    Require(f.client->Ready(), "ready after open");
    Require(f.client->ProcessId() == 0, "no pid before bind");
    Require(f.transport->testStatusCalls == 1, "TEST_STATUS handshake once");
    Require(f.transport->platformCalls == 1, "QUERY_PLATFORM probed");
    const std::uint64_t identity = f.client->Identity();
    Require(identity != 0, "identity assigned");
    Require(f.client->Open(), "second Open is idempotent");
    Require(f.transport->openCalls == 1, "device opened only once");

    f.client->Close();
    Require(!f.client->Ready(), "closed client not ready");
    Require(!f.client->Bound(), "closed client not bound");
    Require(f.client->Identity() != identity, "close advances identity");
    Require(f.transport->closeCalls == 1, "device closed once");
}

void TestOpenFailures() {
    {
        Fixture f;
        f.transport->deviceFails = true;
        Require(!f.client->Open(), "device open failure rejected");
        Require(f.client->LastError() == ERROR_FILE_NOT_FOUND, "device error preserved");
    }
    {
        Fixture f;
        f.transport->testStatusBadMarker = true;
        Require(!f.client->Open(), "bad status marker rejected");
        Require(f.client->LastError() == ERROR_NOT_READY, "bad marker maps to NOT_READY");
        Require(f.transport->closeCalls == 1, "device closed after handshake failure");
    }
    {
        Fixture f;
        f.transport->testStatusFails = true;
        Require(!f.client->Open(), "status ioctl failure rejected");
        Require(f.client->LastError() == ERROR_ACCESS_DENIED, "ioctl error propagated");
    }
    {
        Fixture f;
        f.transport->queryPlatformFails = true;
        Require(f.client->Open(), "optional platform probe failure tolerated");
    }
}

void TestBindLifecycle() {
    Fixture f;
    Require(f.client->Open(), "open");
    Require(!f.client->BindProcess(0), "pid 0 rejected");
    Require(f.client->LastError() == ERROR_INVALID_PARAMETER, "pid 0 error");
    Require(!f.client->Bound(), "not bound after pid 0");

    f.transport->processOpenFails = true;
    Require(!f.client->BindProcess(77), "process open failure rejected");
    Require(f.client->LastError() == ERROR_ACCESS_DENIED, "open process error preserved");

    f.transport->processOpenFails = false;
    f.transport->processAlive = false;
    Require(!f.client->BindProcess(77), "dead process rejected");
    Require(f.client->LastError() == ERROR_PROCESS_ABORTED, "dead process error");
    Require(f.transport->processes.empty(), "dead process handle closed");

    f.transport->processAlive = true;
    f.transport->processQueryFails = true;
    Require(!f.client->BindProcess(77), "query process failure rejected");
    Require(f.transport->processes.empty(), "failed query handle closed");

    f.transport->processQueryFails = false;
    Require(f.client->BindProcess(77), "bind valid process");
    Require(f.client->Bound(), "bound after bind");
    Require(f.client->Ready(), "ready after bind");
    Require(f.client->ProcessId() == 77, "pid recorded");
    const HANDLE firstHandle = f.transport->lastProcess;

    // PID reuse: same pid, different creation time must drop the old handle.
    const auto it = f.transport->processes.find(firstHandle);
    Require(it != f.transport->processes.end(), "first handle tracked");
    it->second.creationTime += 1;
    f.transport->ResetCounters();
    Require(f.client->BindProcess(77), "rebind after process reuse");
    Require(f.client->ProcessId() == 77, "pid remains");
    Require(f.transport->processOpenCalls == 1, "reused pid re-opened process");
    Require(f.transport->lastProcess != firstHandle, "new process handle acquired");
    Require(f.transport->processes.count(firstHandle) == 0, "stale handle closed");
    Require(f.client->Identity() != 0, "identity valid");
}

void TestSingleRead() {
    Fixture f;
    f.OpenAndBind();
    std::vector<unsigned char> buffer(64, 0xAA);
    const std::uint64_t address = 0x140001000ULL;
    Require(f.client->Read(address, buffer.data(), buffer.size()), "single read succeeds");
    CheckExpected(buffer, address);
    Require(f.transport->readCalls == 1, "single read uses one READ IOCTL");
    Require(f.transport->batchCalls == 0, "small read does not use batch");

    // Wrong PID is rejected and zeroed.
    std::fill(buffer.begin(), buffer.end(), static_cast<unsigned char>(0xCC));
    Require(!f.client->ReadForPid(99, address, buffer.data(), buffer.size()),
            "ReadForPid rejects mismatched pid");
    Require(std::all_of(buffer.begin(), buffer.end(), [](unsigned char v) { return v == 0; }),
            "rejected ReadForPid zeroes buffer");

    // Correct PID works.
    Require(f.client->ReadForPid(4242, address, buffer.data(), buffer.size()),
            "ReadForPid accepts bound pid");
    CheckExpected(buffer, address);

    // Invalid address zeroes the validated output range.
    std::fill(buffer.begin(), buffer.end(), static_cast<unsigned char>(0x5A));
    Require(!f.client->Read(0, buffer.data(), 16), "null address rejected");
    Require(buffer[0] == 0, "invalid address zeroes validated output");
    // Null buffer / zero size cannot be cleared and are rejected without touching caller memory.
    std::fill(buffer.begin(), buffer.end(), static_cast<unsigned char>(0x5A));
    Require(!f.client->Read(address, nullptr, 16), "null buffer rejected");
    Require(!f.client->Read(address, buffer.data(), 0), "zero size rejected");
    Require(buffer[0] == 0x5A, "invalid buffer descriptor leaves caller buffer untouched");
    Require(f.client->LastError() == ERROR_INVALID_PARAMETER, "invalid read error");
}

void TestLargeReadSplitsAt64K() {
    Fixture f;
    f.OpenAndBind();
    const std::size_t size = 70000;
    std::vector<unsigned char> buffer(size, 0);
    const std::uint64_t address = 0x2000000ULL;
    Require(f.client->Read(address, buffer.data(), buffer.size()), "70K read succeeds");
    CheckExpected(buffer, address);
    // 64 KiB chunk cannot fit in a batch request (header+entry+data > 64 KiB),
    // so it is served by READ; the remaining 4464 bytes go through READ_BATCH.
    Require(f.transport->readCalls == 1, "oversized chunk served by single READ");
    Require(f.transport->batchCalls == 1, "remainder served by READ_BATCH");
}

void TestReadBatchPacking() {
    Fixture f;
    f.OpenAndBind();
    std::vector<unsigned char> a(8), b(16), c(32);
    std::vector<intel_local::ReadRequest> requests = {
        { 0x100000ULL, a.data(), a.size(), 0, false },
        { 0x200000ULL, b.data(), b.size(), 0, false },
        { 0x300000ULL, c.data(), c.size(), 0, false },
    };
    f.client->ReadBatch(requests);
    for (const auto& r : requests) {
        Require(r.ok && r.bytesRead == r.size, "every batch request succeeds");
    }
    CheckExpected(a, 0x100000ULL);
    CheckExpected(b, 0x200000ULL);
    CheckExpected(c, 0x300000ULL);
    Require(f.transport->batchCalls == 1, "small scatter set packs into one READ_BATCH");
    Require(f.transport->readCalls == 0, "packed set uses no single READ");
}

void TestReadBatchPartialFailure() {
    Fixture f;
    f.OpenAndBind();
    f.transport->failAddress = 0x200000ULL;
    std::vector<unsigned char> a(16), b(16);
    std::fill(a.begin(), a.end(), static_cast<unsigned char>(0x11));
    std::fill(b.begin(), b.end(), static_cast<unsigned char>(0x22));
    std::vector<intel_local::ReadRequest> requests = {
        { 0x100000ULL, a.data(), a.size(), 0, false },
        { 0x200000ULL, b.data(), b.size(), 0, false },
    };
    f.client->ReadBatch(requests);
    Require(requests[0].ok && requests[0].bytesRead == 16, "good entry succeeds");
    CheckExpected(a, 0x100000ULL);
    Require(!requests[1].ok && requests[1].bytesRead == 0, "failed entry isolated");
    Require(std::all_of(b.begin(), b.end(), [](unsigned char v) { return v == 0; }),
            "failed entry buffer zeroed");
    Require(f.transport->batchCalls == 1, "partial failure stays on batch path");
}

void TestReadBatchFallbackWhenUnsupported() {
    Fixture f;
    f.OpenAndBind();
    f.transport->batchUnsupported = true;
    std::vector<unsigned char> a(8), b(8), c(8);
    std::vector<intel_local::ReadRequest> first = {
        { 0x100000ULL, a.data(), a.size(), 0, false },
        { 0x200000ULL, b.data(), b.size(), 0, false },
        { 0x300000ULL, c.data(), c.size(), 0, false },
    };
    f.client->ReadBatch(first);
    for (const auto& r : first) {
        Require(r.ok && r.bytesRead == 8, "fallback single reads succeed");
    }
    CheckExpected(a, 0x100000ULL);
    CheckExpected(b, 0x200000ULL);
    CheckExpected(c, 0x300000ULL);
    Require(f.transport->batchCalls == 1, "batch probe issued once");
    Require(f.transport->readCalls == 3, "fallback issues one READ per request");

    std::vector<intel_local::ReadRequest> second = {
        { 0x400000ULL, a.data(), a.size(), 0, false },
    };
    f.client->ReadBatch(second);
    Require(second[0].ok, "later batch still succeeds via fallback");
    Require(f.transport->batchCalls == 1, "unsupported batch opcode not retried");
    Require(f.transport->readCalls == 4, "later request served by READ");
}

void TestReadShortAndFailureZeroBuffers() {
    {
        Fixture f;
        f.OpenAndBind();
        f.transport->shortRead = true;
        std::vector<unsigned char> buffer(32, 0xEE);
        Require(!f.client->Read(0x100000ULL, buffer.data(), buffer.size()),
                "short read rejected");
        Require(std::all_of(buffer.begin(), buffer.end(), [](unsigned char v) { return v == 0; }),
                "short read zeroes buffer");
        Require(f.client->LastError() == ERROR_PARTIAL_COPY, "short read error");
    }
    {
        Fixture f;
        f.OpenAndBind();
        f.transport->readFails = true;
        std::vector<unsigned char> buffer(32, 0xEE);
        Require(!f.client->Read(0x100000ULL, buffer.data(), buffer.size()),
                "failed read rejected");
        Require(std::all_of(buffer.begin(), buffer.end(), [](unsigned char v) { return v == 0; }),
                "failed read zeroes buffer");
        Require(f.client->LastError() != ERROR_SUCCESS, "failed read carries error");
    }
}

void TestBatchEntryLimit() {
    Fixture f;
    f.OpenAndBind();
    constexpr std::size_t kRequests = VT_HOOK_BATCH_MAX_ENTRIES + 76;
    std::vector<unsigned char> buffers(kRequests);
    std::vector<intel_local::ReadRequest> requests;
    requests.reserve(kRequests);
    for (std::size_t i = 0; i < kRequests; ++i) {
        requests.push_back({ 0x100000ULL + i * 0x10ULL, &buffers[i], 1, 0, false });
    }
    f.client->ReadBatch(requests);
    for (std::size_t i = 0; i < kRequests; ++i) {
        Require(requests[i].ok && requests[i].bytesRead == 1, "entry succeeds");
        Require(buffers[i] == ExpectedByte(0x100000ULL + i * 0x10ULL), "entry byte");
    }
    Require(f.transport->batchCalls == 2, "set larger than 1024 entries uses two batches");
    Require(f.transport->readCalls == 0, "no single reads needed");
}

void TestModuleBase() {
    Fixture f;
    f.OpenAndBind();
    f.transport->modules[L"game.exe"] = 0x7FF600000000ULL;
    Require(f.client->ModuleBase(L"game.exe") == 0x7FF600000000ULL, "module base resolved");
    Require(f.transport->lastModuleName == L"game.exe", "module name encoded as UTF-16");
    Require(f.transport->moduleCalls == 1, "one GET_MODULE_BASE ioctl");
    Require(f.client->ModuleBase(L"missing.dll") == 0, "unknown module returns 0");
    Require(f.client->LastError() == ERROR_NOT_FOUND, "unknown module error");
}

void TestUnboundReadRejected() {
    Fixture f;
    Require(f.client->Open(), "open");
    std::vector<unsigned char> buffer(16, 0x77);
    Require(!f.client->Read(0x100000ULL, buffer.data(), buffer.size()),
            "unbound read rejected");
    Require(std::all_of(buffer.begin(), buffer.end(), [](unsigned char v) { return v == 0; }),
            "unbound read zeroes buffer");
    Require(f.client->LastError() == ERROR_NOT_READY, "unbound read error");
}

} // namespace

int main() {
    try {
        TestOpenHandshake();
        TestOpenFailures();
        TestBindLifecycle();
        TestSingleRead();
        TestLargeReadSplitsAt64K();
        TestReadBatchPacking();
        TestReadBatchPartialFailure();
        TestReadBatchFallbackWhenUnsupported();
        TestReadShortAndFailureZeroBuffers();
        TestBatchEntryLimit();
        TestModuleBase();
        TestUnboundReadRejected();
        std::cout << "PASS IntelLocalClient vt_hook protocol tests\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "FAIL: " << ex.what() << "\n";
        return 1;
    }
}
