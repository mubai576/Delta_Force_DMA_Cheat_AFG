#pragma once
#include <stdint.h>

// ============================================================================
//  vt_hook (KtCtlBroker) local read backend protocol
// ---------------------------------------------------------------------------
//  This header previously described the IntelLocalReader batch-read protocol.
//  It now targets the loaded vt_hook driver (intelAndAmdGeneral.sys, device
//  \\.\KtCtlBroker).
//
//  vt_hook read model (differs from old IntelLocalReader):
//    - single READ=0xDDE6CA85: one IOCTL per address range
//    - READ_BATCH=0x52444201: N (address,length) descriptors in one IOCTL; the
//      driver attaches the target process once and copies every entry, so a
//      scatter set costs one attach instead of one per read
//    - each request carries processId (PID); no BIND-handle step
//    - single length <= 65536 (driver MDL path supports cross-page ranges);
//      the client splits only requests larger than VT_HOOK_MAX_SINGLE_READ
//    - device IOCTL = 0x22E000
// ============================================================================

#define VT_HOOK_PROTOCOL_VERSION 1u

#define VT_HOOK_DEVICE_PATH          L"\\\\.\\KtCtlBroker"
#define VT_HOOK_NT_DEVICE_NAME       L"\\Device\\KtCtlBroker"
#define VT_HOOK_DOS_DEVICE_NAME      L"\\DosDevices\\KtCtlBroker"

#define VT_HOOK_DEVICE_TYPE          0x22Eu
#define VT_HOOK_IOCTL_REQUEST        0x22E000u

#define VT_HOOK_OP_READ              0xDDE6CA85u
#define VT_HOOK_OP_READ_BATCH        0x52444201u   /* batch: attach once, N reads in one IOCTL */
#define VT_HOOK_OP_WRITE_VISIBLE     0x564D4D30u
#define VT_HOOK_OP_GET_MODULE_BASE   0xFCFEFAC1u
#define VT_HOOK_OP_TEST_STATUS       0x33CFFFFDu
#define VT_HOOK_OP_QUERY_CAPABILITIES 0x414D4403u
#define VT_HOOK_OP_QUERY_PLATFORM    0x564D4D04u
#define VT_HOOK_STATUS_MARKER        0x1C2E3A4D5F6C7A8EULL
#define VT_HOOK_PLATFORM_INTEL       1u
#define VT_HOOK_PLATFORM_AMD         2u

#define VT_HOOK_MAX_DATA             65536u
#define VT_HOOK_MAX_MODULE_CHARS     128u
#define VT_HOOK_PAGE_SIZE            4096u
#define VT_HOOK_MAX_SINGLE_READ      65536u
#define VT_HOOK_MAX_TRANSFER         (1024u * 1024u)

#define VT_HOOK_STATUS_SUCCESS       0x00000000u
#define VT_HOOK_STATUS_NOT_SUPPORTED 0xC00000BBu

#pragma pack(push, 8)
/* One batch-read descriptor. Layout MUST match driver VMM_BATCH_READ_ENTRY. */
typedef struct VT_HOOK_BATCH_ENTRY {
    uint64_t address;
    uint32_t length;
    uint32_t outOffset;   /* offset within VT_HOOK_DEVICE_REQUEST.data */
    uint32_t ok;          /* driver writes: 1 copied, 0 failed */
    uint32_t reserved;
} VT_HOOK_BATCH_ENTRY;
#pragma pack(pop)
#define VT_HOOK_BATCH_MAX_ENTRIES    1024u
#define VT_HOOK_BATCH_HDR            8u   /* data[]: u32 count; u32 okCount; then entries */

#pragma pack(push, 8)
/* Wire format identical to the driver's VMM_DEVICE_REQUEST (0x10130 bytes).
   moduleName stored as raw 16-bit units to avoid wchar_t/encoding concerns. */
typedef struct VT_HOOK_DEVICE_REQUEST {
    uint32_t version;          /* 0 */
    uint32_t operation;        /* 4 */
    uint64_t processId;        /* 8 */
    uint64_t address;          /* 16 */
    uint32_t length;           /* 24 */
    uint32_t reserved;         /* 28 */
    uint64_t result;           /* 32 */
    uint32_t operationStatus;  /* 40 */
    uint32_t bytesTransferred; /* 44 */
    uint16_t moduleName[VT_HOOK_MAX_MODULE_CHARS];  /* 48, 256 bytes */
    uint8_t  data[VT_HOOK_MAX_DATA];                /* 304, 65536 bytes */
} VT_HOOK_DEVICE_REQUEST;
#pragma pack(pop)

#define VT_HOOK_REQUEST_SIZE  0x10130u

#ifdef __cplusplus
static_assert(sizeof(VT_HOOK_BATCH_ENTRY) == 24, "batch entry ABI = 24 bytes");
static_assert(sizeof(VT_HOOK_DEVICE_REQUEST) == VT_HOOK_REQUEST_SIZE, "vt_hook request ABI = 0x10130");
static_assert(offsetof(VT_HOOK_DEVICE_REQUEST, processId) == 8, "pid offset");
static_assert(offsetof(VT_HOOK_DEVICE_REQUEST, result) == 32, "result offset");
static_assert(offsetof(VT_HOOK_DEVICE_REQUEST, moduleName) == 48, "moduleName offset");
static_assert(offsetof(VT_HOOK_DEVICE_REQUEST, data) == 304, "data offset");
#endif

/* Compatibility aliases for code that still references INTEL_LOCAL_* names. */
#define INTEL_LOCAL_PROTOCOL_VERSION     VT_HOOK_PROTOCOL_VERSION
#define INTEL_LOCAL_DEVICE_PATH          VT_HOOK_DEVICE_PATH
#define INTEL_LOCAL_MAX_TRANSFER         VT_HOOK_MAX_TRANSFER
#define INTEL_LOCAL_BACKEND_ACTIVE       2u
