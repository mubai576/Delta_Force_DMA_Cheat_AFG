#pragma once
#include <ntifs.h>
#include "IntelLocalProtocol.h"

// Driver-owned lifecycle adapter for the flat C ABI in Intel_sys/inc/tbshv.h.
// Start only after device/registry/pool preparation. On success DriverEntry must
// return success: the worker and possibly VMX cores now reference this image.
//
// The lifecycle status block is internal/diagnostic (used by the backend
// lifecycle self-test); it is NOT part of the vt_hook read wire protocol.
#define INTEL_LOCAL_BACKEND_IDLE     0u
#define INTEL_LOCAL_BACKEND_STARTING 1u
#define INTEL_LOCAL_BACKEND_ACTIVE   2u
#define INTEL_LOCAL_BACKEND_FAILED   3u
#define INTEL_LOCAL_BACKEND_INTEL_VMX 1u

typedef struct INTEL_LOCAL_BACKEND_REPLY {
    ULONG Version;
    ULONG StructBytes;
    ULONG State;
    LONG Status;
    ULONG Backend;
    ULONG CpuCount;
} INTEL_LOCAL_BACKEND_REPLY, *PINTEL_LOCAL_BACKEND_REPLY;

NTSTATUS IntelLocalBackendStart(VOID);
VOID IntelLocalBackendQuery(INTEL_LOCAL_BACKEND_REPLY *Reply);
NTSTATUS IntelLocalBackendReadyStatus(VOID);
