#include "../Driver/IntelLocal/intel_local_backend.h"
#include <stdio.h>
#include <stdlib.h>

static PKSTART_ROUTINE g_Worker;
static PVOID g_WorkerContext;
static ULONG g_Irql;
static BOOLEAN g_IsIntel = TRUE;
static BOOLEAN g_InitResult = TRUE;
static BOOLEAN g_Active = TRUE;
static ULONG g_Count = 20;
static NTSTATUS g_ThreadStatus = STATUS_SUCCESS;
static ULONG g_InitCalls;
static ULONG g_CreateCalls;
static ULONG g_CloseCalls;
static ULONG g_TerminateCalls;

#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition); exit(1); \
} } while (0)

LONG InterlockedExchange(volatile LONG *Target, LONG Value)
{
    LONG previous = *Target;
    *Target = Value;
    return previous;
}
LONG InterlockedCompareExchange(volatile LONG *Target, LONG Value, LONG Expected)
{
    LONG previous = *Target;
    if (previous == Expected) { *Target = Value; }
    return previous;
}
ULONG KeGetCurrentIrql(VOID) { return g_Irql; }
void IntelLocalTestCpuid(int Registers[4], int Leaf)
{
    CHECK(Leaf == 0);
    Registers[0] = 1;
    Registers[1] = g_IsIntel ? 0x756E6547 : 0;
    Registers[2] = 0x6C65746E;
    Registers[3] = 0x49656E69;
}
NTSTATUS PsCreateSystemThread(HANDLE *Thread, ULONG Access,
    OBJECT_ATTRIBUTES *Attributes, HANDLE Process, PVOID Client,
    PKSTART_ROUTINE Routine, PVOID Context)
{
    ++g_CreateCalls;
    CHECK(Access == THREAD_ALL_ACCESS && Process == NULL && Client == NULL);
    CHECK(Attributes->Attributes == OBJ_KERNEL_HANDLE && Routine != NULL);
    if (!NT_SUCCESS(g_ThreadStatus)) { return g_ThreadStatus; }
    g_Worker = Routine;
    g_WorkerContext = Context;
    *Thread = (HANDLE)(uintptr_t)1;
    return STATUS_SUCCESS;
}
NTSTATUS ZwClose(HANDLE Thread)
{
    CHECK(Thread == (HANDLE)(uintptr_t)1);
    ++g_CloseCalls;
    return STATUS_SUCCESS;
}
VOID PsTerminateSystemThread(NTSTATUS Status)
{
    CHECK(Status == STATUS_SUCCESS);
    ++g_TerminateCalls;
}
BOOLEAN TbsHvInit(VOID) { ++g_InitCalls; return g_InitResult; }
BOOLEAN TbsHvIsActive(VOID) { return g_Active; }
ULONG TbsHvCpuCount(VOID) { return g_Count; }

static INTEL_LOCAL_BACKEND_REPLY Query(VOID)
{
    INTEL_LOCAL_BACKEND_REPLY reply;
    memset(&reply, 0xCC, sizeof(reply));
    IntelLocalBackendQuery(&reply);
    CHECK(reply.Version == INTEL_LOCAL_PROTOCOL_VERSION);
    CHECK(reply.StructBytes == 24 && sizeof(reply) == 24);
    CHECK(reply.Backend == INTEL_LOCAL_BACKEND_INTEL_VMX);
    return reply;
}

int main(int argc, char **argv)
{
    INTEL_LOCAL_BACKEND_REPLY reply;
    const char *scenario;
    CHECK(argc == 2);
    scenario = argv[1];
    reply = Query();
    CHECK(reply.State == INTEL_LOCAL_BACKEND_IDLE && reply.CpuCount == 0);
    CHECK(reply.Status == STATUS_DEVICE_NOT_READY);
    CHECK(IntelLocalBackendReadyStatus() == STATUS_DEVICE_NOT_READY);

    if (strcmp(scenario, "vendor") == 0 || strcmp(scenario, "irql") == 0) {
        NTSTATUS expected;
        if (strcmp(scenario, "vendor") == 0) {
            g_IsIntel = FALSE;
            expected = STATUS_NOT_SUPPORTED;
        } else {
            g_Irql = 2;
            expected = STATUS_INVALID_DEVICE_STATE;
        }
        CHECK(IntelLocalBackendStart() == expected);
        CHECK(g_CreateCalls == 0 && g_InitCalls == 0);
        reply = Query();
        CHECK(reply.State == INTEL_LOCAL_BACKEND_IDLE);
    } else {
        if (strcmp(scenario, "thread-failure") == 0) {
            g_ThreadStatus = STATUS_INSUFFICIENT_RESOURCES;
        } else if (strcmp(scenario, "init-failure") == 0) {
            g_InitResult = FALSE;
        } else if (strcmp(scenario, "inactive") == 0) {
            g_Active = FALSE;
        } else if (strcmp(scenario, "zero-cpus") == 0) {
            g_Count = 0;
        } else {
            CHECK(strcmp(scenario, "active") == 0);
        }
        CHECK(IntelLocalBackendStart() == g_ThreadStatus);
        CHECK(g_CreateCalls == 1 && g_InitCalls == 0);
        if (NT_SUCCESS(g_ThreadStatus)) {
            CHECK(g_Worker != NULL && g_CloseCalls == 1);
            reply = Query();
            CHECK(reply.State == INTEL_LOCAL_BACKEND_STARTING);
            CHECK(reply.Status == STATUS_PENDING && reply.CpuCount == 0);
            CHECK(IntelLocalBackendReadyStatus() == STATUS_DEVICE_NOT_READY);
            CHECK(IntelLocalBackendStart() == STATUS_INVALID_DEVICE_STATE);
            CHECK(g_CreateCalls == 1 && g_InitCalls == 0);
            g_Worker(g_WorkerContext);
            CHECK(g_InitCalls == 1 && g_TerminateCalls == 1);
        } else {
            CHECK(g_Worker == NULL && g_CloseCalls == 0);
        }
        reply = Query();
        if (strcmp(scenario, "active") == 0) {
            CHECK(reply.State == INTEL_LOCAL_BACKEND_ACTIVE);
            CHECK(reply.Status == STATUS_SUCCESS && reply.CpuCount == 20);
            CHECK(IntelLocalBackendReadyStatus() == STATUS_SUCCESS);
        } else {
            NTSTATUS expected = NT_SUCCESS(g_ThreadStatus) ?
                STATUS_UNSUCCESSFUL : g_ThreadStatus;
            CHECK(reply.State == INTEL_LOCAL_BACKEND_FAILED);
            CHECK(reply.Status == expected && reply.CpuCount == 0);
            CHECK(IntelLocalBackendReadyStatus() == expected);
        }
        CHECK(IntelLocalBackendStart() == STATUS_INVALID_DEVICE_STATE);
        CHECK(g_CreateCalls == 1);
    }
    printf("PASS backend %s\n", scenario);
    return 0;
}
