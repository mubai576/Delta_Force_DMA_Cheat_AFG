#include "intel_local_bridge.h"

// ============================================================================
//  vt_hook wire-protocol bridge (KtCtlBroker)
// ----------------------------------------------------------------------------
//  Implements the protocol described in Memory/IntelLocalProtocol.h:
//    device      \\.\KtCtlBroker (IoControlCode 0x22E000, METHOD_BUFFERED)
//    request     VT_HOOK_DEVICE_REQUEST (version + operation + pid + fields)
//    operations  TEST_STATUS / QUERY_PLATFORM / READ / READ_BATCH /
//                GET_MODULE_BASE
//  Reads attach to the process named by the request pid (no BIND handle step);
//  batch reads attach once and copy up to VT_HOOK_BATCH_MAX_ENTRIES ranges in
//  one IOCTL. Access is restricted to the device creator (checked below) and
//  the device DACL limits opens to SYSTEM/Administrators. The VMX backend
//  lifecycle is started by DriverEntry; READ/READ_BATCH/GET_MODULE_BASE are
//  gated on IntelLocalBackendReadyStatus() like the previous vt_hook bridge,
//  while the actual copies use MmCopyMemory (never dereferencing user VAs).
// ============================================================================

#define INTEL_LOCAL_CONTEXT_TAG 'cLnI'
#define INTEL_LOCAL_MAX_LDR_MODULES 2048u

// This private class is used only to apply the explicit device DACL below.
static const GUID IntelLocalDeviceClass = {
    0x597e08e1, 0x540d, 0x4dc7,
    { 0x92, 0x89, 0x56, 0xcb, 0x23, 0xfa, 0xad, 0x3c }
};

typedef struct INTEL_LOCAL_FILE_CONTEXT {
    FAST_MUTEX Lock;
    PEPROCESS Owner;
    BOOLEAN CleanedUp;
} INTEL_LOCAL_FILE_CONTEXT, *PINTEL_LOCAL_FILE_CONTEXT;

static NTSTATUS IntelLocalComplete(PIRP Irp, NTSTATUS Status, ULONG_PTR Bytes)
{
    Irp->IoStatus.Status = Status;
    Irp->IoStatus.Information = NT_SUCCESS(Status) ? Bytes : 0;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return Status;
}

static NTSTATUS IntelLocalUnsupported(PDEVICE_OBJECT DeviceObject, PIRP Irp)
{
    UNREFERENCED_PARAMETER(DeviceObject);
    return IntelLocalComplete(Irp, STATUS_INVALID_DEVICE_REQUEST, 0);
}

static BOOLEAN IntelLocalIsCaller(PIRP Irp, PEPROCESS Owner)
{
    return Irp->RequestorMode == UserMode &&
        IoGetRequestorProcess(Irp) == PsGetCurrentProcess() &&
        (Owner == NULL || Owner == PsGetCurrentProcess());
}

static NTSTATUS IntelLocalCreate(PDEVICE_OBJECT DeviceObject, PIRP Irp)
{
    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(Irp);
    PINTEL_LOCAL_FILE_CONTEXT context;
    UNREFERENCED_PARAMETER(DeviceObject);

    if (KeGetCurrentIrql() != PASSIVE_LEVEL ||
        !IntelLocalIsCaller(Irp, NULL) || stack->FileObject == NULL) {
        return IntelLocalComplete(Irp, STATUS_ACCESS_DENIED, 0);
    }
    context = ExAllocatePool2(POOL_FLAG_NON_PAGED,
        sizeof(*context), INTEL_LOCAL_CONTEXT_TAG);
    if (context == NULL) {
        return IntelLocalComplete(Irp, STATUS_INSUFFICIENT_RESOURCES, 0);
    }
    ExInitializeFastMutex(&context->Lock);
    context->Owner = PsGetCurrentProcess();
    ObReferenceObject(context->Owner);
    context->CleanedUp = FALSE;
    stack->FileObject->FsContext = context;
    return IntelLocalComplete(Irp, STATUS_SUCCESS, FILE_OPENED);
}

static NTSTATUS IntelLocalCleanup(PDEVICE_OBJECT DeviceObject, PIRP Irp)
{
    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(Irp);
    PINTEL_LOCAL_FILE_CONTEXT context = stack->FileObject == NULL ? NULL :
        (PINTEL_LOCAL_FILE_CONTEXT)stack->FileObject->FsContext;
    UNREFERENCED_PARAMETER(DeviceObject);

    if (context != NULL) {
        ExAcquireFastMutex(&context->Lock);
        context->CleanedUp = TRUE;
        ExReleaseFastMutex(&context->Lock);
    }
    return IntelLocalComplete(Irp, STATUS_SUCCESS, 0);
}

static NTSTATUS IntelLocalClose(PDEVICE_OBJECT DeviceObject, PIRP Irp)
{
    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(Irp);
    PINTEL_LOCAL_FILE_CONTEXT context = stack->FileObject == NULL ? NULL :
        (PINTEL_LOCAL_FILE_CONTEXT)stack->FileObject->FsContext;
    UNREFERENCED_PARAMETER(DeviceObject);

    if (context != NULL) {
        stack->FileObject->FsContext = NULL;
        ObDereferenceObject(context->Owner);
        ExFreePoolWithTag(context, INTEL_LOCAL_CONTEXT_TAG);
    }
    return IntelLocalComplete(Irp, STATUS_SUCCESS, 0);
}

static NTSTATUS IntelLocalCheckOpen(PINTEL_LOCAL_FILE_CONTEXT Context)
{
    NTSTATUS status;
    ExAcquireFastMutex(&Context->Lock);
    status = Context->CleanedUp ? STATUS_FILE_CLOSED : STATUS_SUCCESS;
    ExReleaseFastMutex(&Context->Lock);
    return status;
}

static NTSTATUS IntelLocalAcquireProcess(ULONG64 Pid, PEPROCESS *Process)
{
    NTSTATUS status;
    *Process = NULL;
    if (Pid == 0 || Pid > 0xFFFFFFFFULL) {
        return STATUS_INVALID_PARAMETER;
    }
    status = PsLookupProcessByProcessId(
        (HANDLE)(ULONG_PTR)(ULONG)Pid, Process);
    if (!NT_SUCCESS(status)) {
        *Process = NULL;
        return status;
    }
    return STATUS_SUCCESS;
}

static BOOLEAN IntelLocalRangeValid(ULONG64 Address, ULONG Length)
{
    ULONG_PTR highest = (ULONG_PTR)MmHighestUserAddress;
    if (Length == 0 || Length > VT_HOOK_MAX_SINGLE_READ) {
        return FALSE;
    }
    if (Address < 0x10000ULL || Address > (ULONG64)highest) {
        return FALSE;
    }
    if ((ULONG_PTR)(Length - 1) > highest - (ULONG_PTR)Address) {
        return FALSE;
    }
    return TRUE;
}

// Copies from the attached process address space. Caller holds no locks; this
// helper takes process exit synchronization and detaches before returning.
static NTSTATUS IntelLocalCopyAttached(
    PEPROCESS Process, ULONG64 Address, PVOID Destination, ULONG Length)
{
    MM_COPY_ADDRESS source;
    SIZE_T copied = 0;
    NTSTATUS status;

    if (!IntelLocalRangeValid(Address, Length)) {
        return STATUS_ACCESS_VIOLATION;
    }
    RtlZeroMemory(Destination, Length);
    source.VirtualAddress = (PVOID)(ULONG_PTR)Address;
    status = MmCopyMemory(Destination, source, Length,
        MM_COPY_MEMORY_VIRTUAL, &copied);
    if (status == STATUS_SUCCESS && copied != Length) {
        status = STATUS_PARTIAL_COPY;
    }
    if (!NT_SUCCESS(status)) {
        // Never leak a readable prefix from a partially copied range.
        RtlZeroMemory(Destination, Length);
    }
    return status;
}

// Copy from the attached process address space without faulting the kernel.
// User pointers from the PEB/LDR are never dereferenced directly: every read
// is bounded to user mode and fault-tolerant via MmCopyMemory.
static BOOLEAN IntelLocalReadUserAttached(ULONG64 Address, PVOID Buffer, ULONG Size)
{
    MM_COPY_ADDRESS source;
    SIZE_T copied = 0;
    ULONG_PTR highest = (ULONG_PTR)MmHighestUserAddress;

    if (Buffer == NULL || Size == 0 || Address < 0x10000ULL ||
        Address > (ULONG64)highest) {
        return FALSE;
    }
    if ((ULONG_PTR)(Size - 1) > highest - (ULONG_PTR)Address) {
        return FALSE;
    }
    RtlZeroMemory(Buffer, Size);
    source.VirtualAddress = (PVOID)(ULONG_PTR)Address;
    return NT_SUCCESS(MmCopyMemory(Buffer, source, Size,
        MM_COPY_MEMORY_VIRTUAL, &copied)) && copied == Size;
}

static NTSTATUS IntelLocalEnterProcess(PEPROCESS Process, KAPC_STATE *State)
{
    NTSTATUS status = PsAcquireProcessExitSynchronization(Process);
    if (!NT_SUCCESS(status)) {
        return status;
    }
    KeStackAttachProcess(Process, State);
    return STATUS_SUCCESS;
}

static VOID IntelLocalLeaveProcess(PEPROCESS Process, KAPC_STATE *State)
{
    KeUnstackDetachProcess(State);
    PsReleaseProcessExitSynchronization(Process);
}

static NTSTATUS IntelLocalReadSingle(VT_HOOK_DEVICE_REQUEST *Request)
{
    PEPROCESS process = NULL;
    KAPC_STATE apc;
    NTSTATUS status;

    if (!IntelLocalRangeValid(Request->address, Request->length)) {
        Request->bytesTransferred = 0;
        return STATUS_INVALID_PARAMETER;
    }
    status = IntelLocalAcquireProcess(Request->processId, &process);
    if (!NT_SUCCESS(status)) {
        RtlZeroMemory(Request->data, Request->length);
        Request->bytesTransferred = 0;
        return status;
    }
    status = IntelLocalEnterProcess(process, &apc);
    if (NT_SUCCESS(status)) {
        status = IntelLocalCopyAttached(process, Request->address,
            Request->data, Request->length);
        IntelLocalLeaveProcess(process, &apc);
    }
    ObDereferenceObject(process);
    if (!NT_SUCCESS(status)) {
        RtlZeroMemory(Request->data, Request->length);
        Request->bytesTransferred = 0;
        return status;
    }
    Request->bytesTransferred = Request->length;
    return STATUS_SUCCESS;
}

static NTSTATUS IntelLocalReadBatch(VT_HOOK_DEVICE_REQUEST *Request)
{
    ULONG count;
    ULONG i;
    ULONG okCount = 0;
    SIZE_T entriesBytes;
    SIZE_T payloadStart;
    SIZE_T maxUsed;
    VT_HOOK_BATCH_ENTRY *entries;
    PEPROCESS process = NULL;
    KAPC_STATE apc;
    NTSTATUS status;

    RtlCopyMemory(&count, Request->data, sizeof(count));
    if (count == 0 || count > VT_HOOK_BATCH_MAX_ENTRIES) {
        return STATUS_INVALID_PARAMETER;
    }
    entriesBytes = (SIZE_T)count * sizeof(VT_HOOK_BATCH_ENTRY);
    payloadStart = VT_HOOK_BATCH_HDR + entriesBytes;
    if (payloadStart > VT_HOOK_MAX_DATA) {
        return STATUS_INVALID_BUFFER_SIZE;
    }
    entries = (VT_HOOK_BATCH_ENTRY *)(Request->data + VT_HOOK_BATCH_HDR);
    maxUsed = payloadStart;

    status = IntelLocalAcquireProcess(Request->processId, &process);
    if (NT_SUCCESS(status)) {
        status = IntelLocalEnterProcess(process, &apc);
    }
    for (i = 0; i < count; ++i) {
        VT_HOOK_BATCH_ENTRY *entry = &entries[i];
        NTSTATUS entryStatus;
        entry->ok = 0;
        entry->reserved = 0;
        if (!NT_SUCCESS(status)) {
            continue;
        }
        if (entry->length == 0 ||
            entry->outOffset < payloadStart ||
            (SIZE_T)entry->outOffset + entry->length > VT_HOOK_MAX_DATA ||
            entry->length > VT_HOOK_MAX_SINGLE_READ) {
            continue;
        }
        entryStatus = IntelLocalCopyAttached(process, entry->address,
            Request->data + entry->outOffset, entry->length);
        if (!NT_SUCCESS(entryStatus)) {
            continue;
        }
        entry->ok = 1;
        ++okCount;
        if ((SIZE_T)entry->outOffset + entry->length > maxUsed) {
            maxUsed = (SIZE_T)entry->outOffset + entry->length;
        }
    }
    if (NT_SUCCESS(status)) {
        IntelLocalLeaveProcess(process, &apc);
    }
    if (process != NULL) {
        ObDereferenceObject(process);
    }
    RtlCopyMemory(Request->data + 4, &okCount, sizeof(okCount));
    Request->bytesTransferred = (ULONG)maxUsed;
    // Per-entry failures are reported through entry->ok; the transport itself
    // succeeded so the caller can keep the successful subset.
    return STATUS_SUCCESS;
}

static BOOLEAN IntelLocalWideNameEquals(
    const UINT16 *RequestName, ULONG RequestMax,
    const WCHAR *ModuleName, ULONG ModuleChars)
{
    ULONG i;
    for (i = 0; i < RequestMax; ++i) {
        WCHAR a = (WCHAR)RequestName[i];
        WCHAR b;
        if (a == 0) {
            break;
        }
        if (i >= ModuleChars) {
            return FALSE;
        }
        b = ModuleName[i];
        if (a >= L'a' && a <= L'z') {
            a = (WCHAR)(a - L'a' + L'A');
        }
        if (b >= L'a' && b <= L'z') {
            b = (WCHAR)(b - L'a' + L'A');
        }
        if (a != b) {
            return FALSE;
        }
    }
    return i > 0 && i == ModuleChars;
}

static NTSTATUS IntelLocalFindModuleBase(
    PEPROCESS Process, const UINT16 *Name, ULONG64 *Base)
{
    KAPC_STATE apc;
    NTSTATUS status;
    PPEB peb;
    ULONG64 ldr = 0;
    LIST_ENTRY head;
    ULONG64 headAddress;
    ULONG64 cursor;
    ULONG index;

    *Base = 0;
    status = IntelLocalEnterProcess(Process, &apc);
    if (!NT_SUCCESS(status)) {
        return status;
    }
    status = STATUS_NOT_FOUND;
    peb = PsGetProcessPeb(Process);
    if (peb != NULL &&
        IntelLocalReadUserAttached(
            (ULONG64)(ULONG_PTR)peb + FIELD_OFFSET(PEB, Ldr),
            &ldr, sizeof(ldr)) &&
        ldr != 0) {
        headAddress = ldr + FIELD_OFFSET(PEB_LDR_DATA, InMemoryOrderModuleList);
        if (IntelLocalReadUserAttached(headAddress, &head, sizeof(head)) &&
            head.Flink != NULL) {
            cursor = (ULONG64)(ULONG_PTR)head.Flink;
            for (index = 0; index < INTEL_LOCAL_MAX_LDR_MODULES; ++index) {
                ULONG64 next = 0;
                ULONG64 entryBase;
                ULONG64 dllBase = 0;
                USHORT nameLength = 0;
                ULONG64 nameBuffer = 0;
                WCHAR moduleName[VT_HOOK_MAX_MODULE_CHARS + 1];

                if (cursor == 0 || cursor == headAddress) {
                    break;
                }
                if (cursor < FIELD_OFFSET(LDR_DATA_TABLE_ENTRY, InMemoryOrderLinks)) {
                    break;
                }
                entryBase = cursor - FIELD_OFFSET(LDR_DATA_TABLE_ENTRY, InMemoryOrderLinks);
                if (!IntelLocalReadUserAttached(cursor, &next, sizeof(next))) {
                    break;
                }
                if (IntelLocalReadUserAttached(
                        entryBase + FIELD_OFFSET(LDR_DATA_TABLE_ENTRY, DllBase),
                        &dllBase, sizeof(dllBase)) &&
                    IntelLocalReadUserAttached(
                        entryBase + FIELD_OFFSET(LDR_DATA_TABLE_ENTRY, BaseDllName),
                        &nameLength, sizeof(nameLength)) &&
                    IntelLocalReadUserAttached(
                        entryBase + FIELD_OFFSET(LDR_DATA_TABLE_ENTRY, BaseDllName) +
                            FIELD_OFFSET(UNICODE_STRING, Buffer),
                        &nameBuffer, sizeof(nameBuffer)) &&
                    dllBase != 0 && nameBuffer != 0 &&
                    nameLength > 0 && (nameLength & (sizeof(WCHAR) - 1)) == 0 &&
                    nameLength <= VT_HOOK_MAX_MODULE_CHARS * sizeof(WCHAR)) {
                    if (IntelLocalReadUserAttached(nameBuffer, moduleName, nameLength)) {
                        const ULONG chars = nameLength / sizeof(WCHAR);
                        moduleName[chars] = L'\0';
                        if (IntelLocalWideNameEquals(Name, VT_HOOK_MAX_MODULE_CHARS,
                                moduleName, chars)) {
                            *Base = dllBase;
                            status = STATUS_SUCCESS;
                            break;
                        }
                    }
                }
                if (next == cursor) {
                    break;
                }
                cursor = next;
            }
        }
    }
    IntelLocalLeaveProcess(Process, &apc);
    return status;
}

static NTSTATUS IntelLocalGetModuleBase(VT_HOOK_DEVICE_REQUEST *Request)
{
    PEPROCESS process = NULL;
    NTSTATUS status;
    ULONG64 base = 0;

    Request->result = 0;
    status = IntelLocalAcquireProcess(Request->processId, &process);
    if (!NT_SUCCESS(status)) {
        return status;
    }
    status = IntelLocalFindModuleBase(process, Request->moduleName, &base);
    ObDereferenceObject(process);
    if (NT_SUCCESS(status)) {
        Request->result = base;
    }
    return status;
}

static NTSTATUS IntelLocalDispatch(VT_HOOK_DEVICE_REQUEST *Request)
{
    NTSTATUS ready;

    switch (Request->operation) {
    case VT_HOOK_OP_TEST_STATUS:
        Request->result = VT_HOOK_STATUS_MARKER;
        Request->bytesTransferred = 0;
        return STATUS_SUCCESS;
    case VT_HOOK_OP_QUERY_PLATFORM:
        Request->result = VT_HOOK_PLATFORM_INTEL;
        Request->bytesTransferred = 0;
        return STATUS_SUCCESS;
    case VT_HOOK_OP_QUERY_CAPABILITIES:
        // Bit 0: READ, bit 1: READ_BATCH, bit 2: GET_MODULE_BASE.
        Request->result = 0x7ULL;
        Request->bytesTransferred = 0;
        return STATUS_SUCCESS;
    case VT_HOOK_OP_READ:
        ready = IntelLocalBackendReadyStatus();
        if (!NT_SUCCESS(ready)) {
            return ready;
        }
        return IntelLocalReadSingle(Request);
    case VT_HOOK_OP_READ_BATCH:
        ready = IntelLocalBackendReadyStatus();
        if (!NT_SUCCESS(ready)) {
            return ready;
        }
        return IntelLocalReadBatch(Request);
    case VT_HOOK_OP_GET_MODULE_BASE:
        ready = IntelLocalBackendReadyStatus();
        if (!NT_SUCCESS(ready)) {
            return ready;
        }
        return IntelLocalGetModuleBase(Request);
    default:
        return STATUS_INVALID_DEVICE_REQUEST;
    }
}

static NTSTATUS IntelLocalDeviceControl(PDEVICE_OBJECT DeviceObject, PIRP Irp)
{
    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(Irp);
    PINTEL_LOCAL_FILE_CONTEXT context = stack->FileObject == NULL ? NULL :
        (PINTEL_LOCAL_FILE_CONTEXT)stack->FileObject->FsContext;
    ULONG inputBytes = stack->Parameters.DeviceIoControl.InputBufferLength;
    ULONG outputBytes = stack->Parameters.DeviceIoControl.OutputBufferLength;
    PVOID buffer = Irp->AssociatedIrp.SystemBuffer;
    NTSTATUS status;
    UNREFERENCED_PARAMETER(DeviceObject);

    if (KeGetCurrentIrql() != PASSIVE_LEVEL || context == NULL ||
        !IntelLocalIsCaller(Irp, context->Owner)) {
        return IntelLocalComplete(Irp, STATUS_ACCESS_DENIED, 0);
    }
    status = IntelLocalCheckOpen(context);
    if (!NT_SUCCESS(status)) {
        return IntelLocalComplete(Irp, status, 0);
    }
    if (stack->Parameters.DeviceIoControl.IoControlCode != VT_HOOK_IOCTL_REQUEST) {
        return IntelLocalComplete(Irp, STATUS_INVALID_DEVICE_REQUEST, 0);
    }
    if (buffer == NULL ||
        inputBytes != sizeof(VT_HOOK_DEVICE_REQUEST) ||
        outputBytes != sizeof(VT_HOOK_DEVICE_REQUEST)) {
        return IntelLocalComplete(Irp, STATUS_INVALID_BUFFER_SIZE, 0);
    }
    {
        VT_HOOK_DEVICE_REQUEST *request = (VT_HOOK_DEVICE_REQUEST *)buffer;
        if (request->version != VT_HOOK_PROTOCOL_VERSION) {
            return IntelLocalComplete(Irp, STATUS_REVISION_MISMATCH, 0);
        }
        status = IntelLocalDispatch(request);
        request->operationStatus = (ULONG)status;
        if (!NT_SUCCESS(status)) {
            request->bytesTransferred = 0;
            if (request->operation != VT_HOOK_OP_READ &&
                request->operation != VT_HOOK_OP_READ_BATCH) {
                request->result = 0;
            }
        }
    }
    // Transport-level success: per-operation status lives in operationStatus,
    // which is what the client (IssueVtHook) inspects.
    return IntelLocalComplete(Irp, STATUS_SUCCESS, sizeof(VT_HOOK_DEVICE_REQUEST));
}

NTSTATUS DriverEntry(PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath)
{
    UNICODE_STRING deviceName;
    UNICODE_STRING linkName;
    UNICODE_STRING security;
    PDEVICE_OBJECT device = NULL;
    NTSTATUS status;
    ULONG i;

    RtlInitUnicodeString(&deviceName, VT_HOOK_NT_DEVICE_NAME);
    RtlInitUnicodeString(&linkName, VT_HOOK_DOS_DEVICE_NAME);
    RtlInitUnicodeString(&security, L"D:P(A;;GA;;;SY)(A;;GA;;;BA)");
    for (i = 0; i <= IRP_MJ_MAXIMUM_FUNCTION; ++i) {
        DriverObject->MajorFunction[i] = IntelLocalUnsupported;
    }
    DriverObject->MajorFunction[IRP_MJ_CREATE] = IntelLocalCreate;
    DriverObject->MajorFunction[IRP_MJ_CLEANUP] = IntelLocalCleanup;
    DriverObject->MajorFunction[IRP_MJ_CLOSE] = IntelLocalClose;
    DriverObject->MajorFunction[IRP_MJ_DEVICE_CONTROL] = IntelLocalDeviceControl;
    DriverObject->DriverUnload = NULL;

    status = IoCreateDeviceSecure(DriverObject, 0, &deviceName,
        VT_HOOK_DEVICE_TYPE, FILE_DEVICE_SECURE_OPEN, FALSE,
        &security, &IntelLocalDeviceClass, &device);
    if (!NT_SUCCESS(status)) {
        return status;
    }
    device->Flags |= DO_BUFFERED_IO;
    status = IoCreateSymbolicLink(&linkName, &deviceName);
    if (!NT_SUCCESS(status)) {
        IoDeleteDevice(device);
        return status;
    }
    // Finish all root-only device setup before starting the backend. The worker
    // invokes TbsHvInit through its C ABI; never run the standalone reference
    // DriverEntry synchronously on the loader thread.
    UNREFERENCED_PARAMETER(RegistryPath);
    status = IntelLocalBackendStart();
    if (!NT_SUCCESS(status)) {
        IoDeleteSymbolicLink(&linkName);
        IoDeleteDevice(device);
        return status;
    }
    // The reference driver intentionally installs no unload routine. Retain
    // that lifetime: only per-file references are released by CLEANUP/CLOSE.
    device->Flags &= ~DO_DEVICE_INITIALIZING;
    return STATUS_SUCCESS;
}
