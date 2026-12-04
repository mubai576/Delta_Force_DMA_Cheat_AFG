#pragma once
#include <stdint.h>

// Shared x64 user/kernel ABI. No VMX controls, physical reads or write commands.
#define INTEL_LOCAL_PROTOCOL_VERSION 1u
#define INTEL_LOCAL_DEVICE_TYPE 0x8337u
#define INTEL_LOCAL_READ_ACCESS 1u
#define INTEL_LOCAL_CTL(function) ((INTEL_LOCAL_DEVICE_TYPE << 16) | (INTEL_LOCAL_READ_ACCESS << 14) | ((function) << 2))
#define INTEL_LOCAL_IOCTL_QUERY INTEL_LOCAL_CTL(0x800u)
#define INTEL_LOCAL_IOCTL_BIND INTEL_LOCAL_CTL(0x801u)
#define INTEL_LOCAL_IOCTL_READ_BATCH INTEL_LOCAL_CTL(0x802u)
#define INTEL_LOCAL_IOCTL_QUERY_BACKEND INTEL_LOCAL_CTL(0x803u)
#define INTEL_LOCAL_MAX_REQUESTS 256u
#define INTEL_LOCAL_MAX_TRANSFER (1024u * 1024u)
#define INTEL_LOCAL_CAP_READ_BATCH 1u
#define INTEL_LOCAL_CAP_BACKEND_STATUS 2u
#define INTEL_LOCAL_BACKEND_IDLE 0u
#define INTEL_LOCAL_BACKEND_STARTING 1u
#define INTEL_LOCAL_BACKEND_ACTIVE 2u
#define INTEL_LOCAL_BACKEND_FAILED 3u
#define INTEL_LOCAL_BACKEND_INTEL_VMX 2u
#define INTEL_LOCAL_DEVICE_PATH L"\\\\.\\IntelLocalReader"
#define INTEL_LOCAL_NT_DEVICE_NAME L"\\Device\\IntelLocalReader"
#define INTEL_LOCAL_DOS_DEVICE_NAME L"\\DosDevices\\IntelLocalReader"

#pragma pack(push, 8)
typedef struct INTEL_LOCAL_QUERY_REPLY {
    uint32_t Version;
    uint32_t StructBytes;
    uint32_t Capabilities;
    uint32_t MaxRequests;
    uint32_t MaxTransfer;
    uint32_t Reserved;
} INTEL_LOCAL_QUERY_REPLY;

// Optional, read-only extension advertised by CAP_BACKEND_STATUS. QUERY remains
// available during startup. BIND/READ_BATCH require the ACTIVE state. Status is
// STATUS_DEVICE_NOT_READY (idle), STATUS_PENDING (starting), zero (active), or
// a failing NTSTATUS (failed). CpuCount is zero until ACTIVE.
typedef struct INTEL_LOCAL_BACKEND_REPLY {
    uint32_t Version;
    uint32_t StructBytes;
    uint32_t State;
    int32_t Status;
    uint32_t Backend;
    uint32_t CpuCount;
} INTEL_LOCAL_BACKEND_REPLY;

typedef struct INTEL_LOCAL_BIND_REQUEST {
    uint32_t Version;
    uint32_t Reserved;
    // A caller-owned process handle with PROCESS_VM_READ. The driver validates
    // it with ObReferenceObjectByHandle(..., UserMode, ...); it never accepts PID
    // alone as permission to read another process.
    uint64_t ProcessHandle;
} INTEL_LOCAL_BIND_REQUEST;

typedef struct INTEL_LOCAL_BATCH_HEADER {
    uint32_t Version;
    uint32_t Count;
} INTEL_LOCAL_BATCH_HEADER;

typedef struct INTEL_LOCAL_READ_REQUEST {
    uint64_t Address;
    uint32_t Size;
    uint32_t Reserved;
} INTEL_LOCAL_READ_REQUEST;

typedef struct INTEL_LOCAL_READ_RESULT {
    int32_t Status;       // NTSTATUS, zero on complete success.
    uint32_t BytesRead;
} INTEL_LOCAL_READ_RESULT;
// Input: header + Count requests. Output: header + Count results + packed data,
// reserving Size bytes for EVERY request, even when its read fails. Total output
// (including headers/results) must fit MaxTransfer. BytesRead is authoritative;
// callers expose an item only for Status == 0 && BytesRead == requested Size.
#pragma pack(pop)

#ifdef __cplusplus
static_assert(sizeof(INTEL_LOCAL_QUERY_REPLY)==24,"IntelLocal query ABI");
static_assert(sizeof(INTEL_LOCAL_BACKEND_REPLY)==24,"IntelLocal backend ABI");
static_assert(sizeof(INTEL_LOCAL_BIND_REQUEST)==16,"IntelLocal bind ABI");
static_assert(sizeof(INTEL_LOCAL_BATCH_HEADER)==8,"IntelLocal batch ABI");
static_assert(sizeof(INTEL_LOCAL_READ_REQUEST)==16,"IntelLocal request ABI");
static_assert(sizeof(INTEL_LOCAL_READ_RESULT)==8,"IntelLocal result ABI");
#endif
