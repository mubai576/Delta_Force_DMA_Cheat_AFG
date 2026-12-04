#include "intel_local_backend.h"
#include <intrin.h>
#include "tbshv.h"

// Matches the one-shot lifecycle in the reference HvIntel.cpp. This bridge is C,
// so it consumes tbshv.h directly rather than importing a kernel C++ interface
// into the user-mode application. No standalone reference DriverEntry is run.
static volatile LONG g_BackendState = INTEL_LOCAL_BACKEND_IDLE;
static volatile LONG g_BackendStatus = (LONG)STATUS_DEVICE_NOT_READY;
static ULONG g_BackendCpuCount;

static VOID IntelLocalBackendWorker(PVOID Context)
{
    ULONG count = 0;
    UNREFERENCED_PARAMETER(Context);

    if (TbsHvInit() && TbsHvIsActive()) {
        count = TbsHvCpuCount();
    }
    if (count != 0) {
        // Publish all payload fields before the terminal state. Query uses an
        // interlocked read as the matching barrier, so it never reports ACTIVE
        // with a stale CPU count or STATUS_PENDING.
        g_BackendCpuCount = count;
        InterlockedExchange(&g_BackendStatus, (LONG)STATUS_SUCCESS);
        InterlockedExchange(&g_BackendState, INTEL_LOCAL_BACKEND_ACTIVE);
    } else {
        // The C init ABI returns BOOLEAN; its detailed failure diagnostics stay
        // with the reference backend. Do not invent an NTSTATUS for that cause.
        InterlockedExchange(&g_BackendStatus, (LONG)STATUS_UNSUCCESSFUL);
        InterlockedExchange(&g_BackendState, INTEL_LOCAL_BACKEND_FAILED);
    }
    PsTerminateSystemThread(STATUS_SUCCESS);
}

NTSTATUS IntelLocalBackendStart(VOID)
{
    HANDLE thread = NULL;
    OBJECT_ATTRIBUTES attributes;
    NTSTATUS status;
    int vendor[4];

    if (KeGetCurrentIrql() != PASSIVE_LEVEL) {
        return STATUS_INVALID_DEVICE_STATE;
    }
    // The reference is an Intel-only implementation. The C init path performs
    // its own VMX/EPT and processor-topology checks on the worker thread.
    __cpuid(vendor, 0);
    if (vendor[1] != 0x756E6547 || vendor[3] != 0x49656E69 ||
        vendor[2] != 0x6C65746E) {
        return STATUS_NOT_SUPPORTED;
    }
    if (InterlockedCompareExchange(&g_BackendState,
            INTEL_LOCAL_BACKEND_STARTING, INTEL_LOCAL_BACKEND_IDLE) !=
            INTEL_LOCAL_BACKEND_IDLE) {
        return STATUS_INVALID_DEVICE_STATE;
    }
    InterlockedExchange(&g_BackendStatus, (LONG)STATUS_PENDING);
    InitializeObjectAttributes(&attributes, NULL, OBJ_KERNEL_HANDLE, NULL, NULL);
    status = PsCreateSystemThread(&thread, THREAD_ALL_ACCESS, &attributes,
        NULL, NULL, IntelLocalBackendWorker, NULL);
    if (!NT_SUCCESS(status)) {
        InterlockedExchange(&g_BackendStatus, (LONG)status);
        InterlockedExchange(&g_BackendState, INTEL_LOCAL_BACKEND_FAILED);
        return status;
    }
    ZwClose(thread);
    // Never wait here. The worker can turn its calling core into a guest;
    // DriverEntry must remain free to finish and return to the loader.
    return STATUS_SUCCESS;
}

VOID IntelLocalBackendQuery(INTEL_LOCAL_BACKEND_REPLY *Reply)
{
    LONG state = InterlockedCompareExchange(&g_BackendState, 0, 0);
    RtlZeroMemory(Reply, sizeof(*Reply));
    Reply->Version = INTEL_LOCAL_PROTOCOL_VERSION;
    Reply->StructBytes = sizeof(*Reply);
    Reply->State = (ULONG)state;
    Reply->Backend = INTEL_LOCAL_BACKEND_INTEL_VMX;
    switch (state) {
    case INTEL_LOCAL_BACKEND_ACTIVE:
        Reply->Status = STATUS_SUCCESS;
        Reply->CpuCount = g_BackendCpuCount;
        break;
    case INTEL_LOCAL_BACKEND_FAILED:
        Reply->Status = InterlockedCompareExchange(&g_BackendStatus, 0, 0);
        break;
    case INTEL_LOCAL_BACKEND_STARTING:
        Reply->Status = STATUS_PENDING;
        break;
    default:
        Reply->Status = STATUS_DEVICE_NOT_READY;
        break;
    }
}

NTSTATUS IntelLocalBackendReadyStatus(VOID)
{
    INTEL_LOCAL_BACKEND_REPLY reply;
    IntelLocalBackendQuery(&reply);
    if (reply.State == INTEL_LOCAL_BACKEND_ACTIVE) {
        return STATUS_SUCCESS;
    }
    return reply.State == INTEL_LOCAL_BACKEND_FAILED ?
        reply.Status : STATUS_DEVICE_NOT_READY;
}
