#pragma once
#include <ntifs.h>
#include "IntelLocalProtocol.h"

// Driver-owned lifecycle adapter for the flat C ABI in Intel_sys/inc/tbshv.h.
// Start only after device/registry/pool preparation. On success DriverEntry must
// return success: the worker and possibly VMX cores now reference this image.
NTSTATUS IntelLocalBackendStart(VOID);
VOID IntelLocalBackendQuery(INTEL_LOCAL_BACKEND_REPLY *Reply);
NTSTATUS IntelLocalBackendReadyStatus(VOID);
