#include "../Platform/Atk/AtkVmExitWire.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>

namespace {

int g_failures = 0;

void Check(bool condition, int line, const char* expression) {
    if (!condition) {
        std::cerr << "FAIL line " << line << ": " << expression << "\n";
        ++g_failures;
    }
}

#define CHECK(expression) Check((expression), __LINE__, #expression)

}  // namespace

int main() {
    using namespace atk_vmexit_wire;

    CHECK(sizeof(MessageHeader) == 32u);
    CHECK(sizeof(ResponseHeader) == 32u);
    CHECK(sizeof(Envelope) == 96u);
    CHECK(offsetof(Envelope, auth_token) == 16u);
    CHECK(offsetof(Envelope, command) == 32u);
    CHECK(offsetof(Envelope, output_written) == 68u);
    CHECK(offsetof(Envelope, ticket_id) == 72u);

    const std::uint64_t zero_token[2] = {0u, 0u};
    const std::uint64_t token[2] = {0x1122334455667788ULL,
                                    0x99AABBCCDDEEFF00ULL};
    CHECK(!IsValidToken(nullptr));
    CHECK(!IsValidToken(zero_token));
    CHECK(IsValidToken(token));

    CHECK(!IsFunctionalOpcode(0u));
    CHECK(IsFunctionalOpcode(1u));
    CHECK(!IsFunctionalOpcode(kOpAdminLifecycle));
    CHECK(IsFunctionalOpcode(kOpThreadContext));
    CHECK(IsFunctionalOpcode(kOpProtectStatus));
    CHECK(!IsFunctionalOpcode(kOpProtectStatus + 1u));

    std::uint8_t request[sizeof(MessageHeader)]{};
    auto* header = reinterpret_cast<MessageHeader*>(request);
    InitializeRequestHeader(header, kOpInputCtrl, sizeof(request), 77u);
    std::uint64_t request_id = 0u;
    CHECK(ValidateRequest(request, sizeof(request), kOpInputCtrl,
                          &request_id));
    CHECK(request_id == 77u);
    CHECK(!ValidateRequest(request, sizeof(request), kOpInputStatus,
                           nullptr));
    header->struct_size += 1u;
    CHECK(!ValidateRequest(request, sizeof(request), kOpInputCtrl, nullptr));
    header->struct_size = sizeof(request);
    header->flags = 1u;
    CHECK(!ValidateRequest(request, sizeof(request), kOpInputCtrl, nullptr));
    header->flags = 0u;
    header->reserved = 1u;
    CHECK(!ValidateRequest(request, sizeof(request), kOpInputCtrl, nullptr));
    header->reserved = 0u;

    InitializeRequestHeader(header, kOpAdminLifecycle, sizeof(request), 88u);
    CHECK(!ValidateRequest(request, sizeof(request), kOpAdminLifecycle,
                           nullptr));
    InitializeRequestHeader(header, kOpInputCtrl, sizeof(request), 99u);
    CHECK(ValidateRequest(request, sizeof(request), kOpInputCtrl, nullptr));

    std::uint8_t input[4] = {1u, 2u, 3u, 4u};
    std::uint8_t output[8]{};
    Envelope exec = MakeExecEnvelope(
        token, kOpInputCtrl, input, sizeof(input), output, sizeof(output));
    CHECK(exec.magic == kVmExitMagic);
    CHECK(exec.version == kVmExitVersion);
    CHECK(exec.struct_size == sizeof(Envelope));
    CHECK(exec.auth_token[0] == token[0]);
    CHECK(exec.auth_token[1] == token[1]);
    CHECK(exec.command == kCommandExec);
    CHECK(exec.opcode == kOpInputCtrl);
    CHECK(exec.input_va ==
          static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(input)));
    CHECK(exec.input_length == sizeof(input));
    CHECK(exec.output_va ==
          static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(output)));
    CHECK(exec.output_capacity == sizeof(output));

    Envelope ping = MakePingEnvelope(token);
    CHECK(ping.command == kCommandPing);
    CHECK(ping.opcode == 0u);
    CHECK(ping.input_length == 0u);
    CHECK(ping.output_capacity == 0u);

    std::uint8_t response[sizeof(ResponseHeader) + 8u]{};
    auto* response_header = reinterpret_cast<ResponseHeader*>(response);
    response_header->magic = kAbiMagic;
    response_header->version = kAbiVersion;
    response_header->opcode = kOpInputStatus;
    response_header->struct_size = sizeof(response);
    response_header->request_id = 123u;
    response_header->op_status = static_cast<std::int32_t>(0xC0000022u);
    ResponseHeader decoded{};
    CHECK(ValidateResponse(response, sizeof(response), kOpInputStatus, 123u,
                           &decoded));
    CHECK(decoded.op_status == static_cast<std::int32_t>(0xC0000022u));
    CHECK(!ValidateResponse(response, sizeof(response), kOpInputStatus, 124u,
                            nullptr));
    response_header->flags = 1u;
    CHECK(!ValidateResponse(response, sizeof(response), kOpInputStatus, 123u,
                            nullptr));
    response_header->flags = 0u;
    CHECK(!ValidateResponse(response, sizeof(ResponseHeader) - 1u,
                            kOpInputStatus, 123u, nullptr));

    if (g_failures != 0) {
        std::cerr << "AtkVmExitWireTests: " << g_failures << " failures\n";
        return 1;
    }
    std::cout << "AtkVmExitWireTests: all checks passed\n";
    return 0;
}
