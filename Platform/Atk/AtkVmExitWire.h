#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace atk_vmexit_wire {

inline constexpr std::uint32_t kAbiMagic = 0x31464B54u;
inline constexpr std::uint32_t kAbiVersion = 0x00010000u;
inline constexpr std::uint64_t kVmExitMagic = 0x41544B46564D4558ULL;
inline constexpr std::uint32_t kVmExitVersion = 1u;
inline constexpr std::uint32_t kMaxMailboxBytes = 64u * 1024u;

inline constexpr std::uint32_t kOpQueryInfo = 1u;
inline constexpr std::uint32_t kOpGetMemMap = 2u;
inline constexpr std::uint32_t kOpReadPhys = 3u;
inline constexpr std::uint32_t kOpAdminLifecycle = 11u;
inline constexpr std::uint32_t kOpReadChain = 13u;
inline constexpr std::uint32_t kOpThreadContext = 14u;
inline constexpr std::uint32_t kOpCaptureCtrl = 15u;
inline constexpr std::uint32_t kOpCapturePoll = 16u;
inline constexpr std::uint32_t kOpInputCtrl = 17u;
inline constexpr std::uint32_t kOpInputSubmit = 18u;
inline constexpr std::uint32_t kOpInputStatus = 19u;
inline constexpr std::uint32_t kOpScreenGuardCtrl = 20u;
inline constexpr std::uint32_t kOpScreenGuardQuery = 21u;
inline constexpr std::uint32_t kOpProtectCtrl = 22u;
inline constexpr std::uint32_t kOpProtectStatus = 23u;

enum VmExitCommand : std::uint32_t {
    kCommandPing = 1u,
    kCommandExec = 2u,
    kCommandPoll = 3u,
};

#pragma pack(push, 8)

struct MessageHeader {
    std::uint32_t magic;
    std::uint32_t version;
    std::uint32_t opcode;
    std::uint32_t struct_size;
    std::uint64_t request_id;
    std::uint32_t flags;
    std::uint32_t reserved;
};

struct ResponseHeader {
    std::uint32_t magic;
    std::uint32_t version;
    std::uint32_t opcode;
    std::uint32_t struct_size;
    std::uint64_t request_id;
    std::int32_t op_status;
    std::uint32_t flags;
};

struct Envelope {
    std::uint64_t magic;
    std::uint32_t version;
    std::uint32_t struct_size;
    std::uint64_t auth_token[2];
    std::uint32_t command;
    std::uint32_t opcode;
    std::uint64_t input_va;
    std::uint32_t input_length;
    std::uint32_t reserved0;
    std::uint64_t output_va;
    std::uint32_t output_capacity;
    std::uint32_t output_written;
    std::uint64_t ticket_id;
    std::uint64_t fault_va;
    std::int32_t status;
    std::uint32_t reserved1;
};

#pragma pack(pop)

static_assert(sizeof(MessageHeader) == 32u, "ATK_MSG_HEADER mismatch");
static_assert(sizeof(ResponseHeader) == 32u, "ATK_RESP_HEADER mismatch");
static_assert(sizeof(Envelope) == 96u, "ATK_VMEXIT_ENVELOPE mismatch");
static_assert(offsetof(Envelope, command) == 32u,
              "ATK_VMEXIT_ENVELOPE command offset mismatch");
static_assert(offsetof(Envelope, output_written) == 68u,
              "ATK_VMEXIT_ENVELOPE output-written offset mismatch");
static_assert(offsetof(Envelope, ticket_id) == 72u,
              "ATK_VMEXIT_ENVELOPE ticket offset mismatch");

inline bool IsValidToken(const std::uint64_t token[2]) noexcept {
    return token && (token[0] != 0u || token[1] != 0u);
}

inline void InitializeRequestHeader(MessageHeader* header,
                                    std::uint32_t opcode,
                                    std::uint32_t struct_size,
                                    std::uint64_t request_id) noexcept {
    if (!header) return;
    *header = MessageHeader{};
    header->magic = kAbiMagic;
    header->version = kAbiVersion;
    header->opcode = opcode;
    header->struct_size = struct_size;
    header->request_id = request_id;
}

// Management remains in ATKd. Direct VMCALL only carries execution commands.
inline bool IsFunctionalOpcode(std::uint32_t opcode) noexcept {
    return opcode >= 1u && opcode <= kOpProtectStatus &&
           opcode != kOpAdminLifecycle;
}

inline bool ValidateRequest(const void* bytes,
                            std::size_t byte_count,
                            std::uint32_t expected_opcode,
                            std::uint64_t* out_request_id = nullptr) noexcept {
    if (!bytes || byte_count < sizeof(MessageHeader) ||
        byte_count > kMaxMailboxBytes ||
        byte_count > UINT32_MAX) {
        return false;
    }
    MessageHeader header{};
    std::memcpy(&header, bytes, sizeof(header));
    if (header.magic != kAbiMagic || header.version != kAbiVersion ||
        header.opcode != expected_opcode ||
        header.struct_size != static_cast<std::uint32_t>(byte_count) ||
        header.flags != 0u || header.reserved != 0u ||
        !IsFunctionalOpcode(header.opcode)) {
        return false;
    }
    if (out_request_id) *out_request_id = header.request_id;
    return true;
}

inline bool ValidateResponse(const void* bytes,
                             std::size_t byte_count,
                             std::uint32_t expected_opcode,
                             std::uint64_t expected_request_id,
                             ResponseHeader* out_header = nullptr) noexcept {
    if (!bytes || byte_count < sizeof(ResponseHeader) ||
        byte_count > kMaxMailboxBytes ||
        byte_count > UINT32_MAX) {
        return false;
    }
    ResponseHeader header{};
    std::memcpy(&header, bytes, sizeof(header));
    if (header.magic != kAbiMagic || header.version != kAbiVersion ||
        header.opcode != expected_opcode ||
        header.struct_size != static_cast<std::uint32_t>(byte_count) ||
        header.request_id != expected_request_id ||
        header.flags != 0u) {
        return false;
    }
    if (out_header) *out_header = header;
    return true;
}

inline Envelope MakeExecEnvelope(const std::uint64_t token[2],
                                 std::uint32_t opcode,
                                 const void* input,
                                 std::uint32_t input_length,
                                 void* output,
                                 std::uint32_t output_capacity) noexcept {
    Envelope envelope{};
    envelope.magic = kVmExitMagic;
    envelope.version = kVmExitVersion;
    envelope.struct_size = sizeof(envelope);
    if (token) {
        envelope.auth_token[0] = token[0];
        envelope.auth_token[1] = token[1];
    }
    envelope.command = kCommandExec;
    envelope.opcode = opcode;
    envelope.input_va = static_cast<std::uint64_t>(
        reinterpret_cast<std::uintptr_t>(input));
    envelope.input_length = input_length;
    envelope.output_va = static_cast<std::uint64_t>(
        reinterpret_cast<std::uintptr_t>(output));
    envelope.output_capacity = output_capacity;
    return envelope;
}

inline Envelope MakePingEnvelope(const std::uint64_t token[2]) noexcept {
    Envelope envelope{};
    envelope.magic = kVmExitMagic;
    envelope.version = kVmExitVersion;
    envelope.struct_size = sizeof(envelope);
    if (token) {
        envelope.auth_token[0] = token[0];
        envelope.auth_token[1] = token[1];
    }
    envelope.command = kCommandPing;
    return envelope;
}

}  // namespace atk_vmexit_wire
