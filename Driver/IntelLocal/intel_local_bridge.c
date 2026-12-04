#include "intel_local_bridge.h"

#define INTEL_LOCAL_CONTEXT_TAG 'cLnI'
#define INTEL_LOCAL_REQUEST_TAG 'rLnI'

C_ASSERT(sizeof(INTEL_LOCAL_QUERY_REPLY) == 24);
C_ASSERT(sizeof(INTEL_LOCAL_BACKEND_REPLY) == 24);
C_ASSERT(sizeof(INTEL_LOCAL_BIND_REQUEST) == 16);
C_ASSERT(sizeof(INTEL_LOCAL_BATCH_HEADER) == 8);
C_ASSERT(sizeof(INTEL_LOCAL_READ_REQUEST) == 16);
C_ASSERT(sizeof(INTEL_LOCAL_READ_RESULT) == 8);
C_ASSERT((INTEL_LOCAL_IOCTL_READ_BATCH & 3u) == METHOD_BUFFERED);
C_ASSERT(((INTEL_LOCAL_IOCTL_BIND >> 14) & 3u) == FILE_READ_DATA);

// This private class is used only to apply the explicit device DACL below.
static const GUID IntelLocalDeviceClass = {
    0x597e08e1, 0x540d, 0x4dc7,
    { 0x92, 0x89, 0x56, 0xcb, 0x23, 0xfa, 0xad, 0x3c }
};

typedef struct INTEL_LOCAL_FILE_CONTEXT {
    FAST_MUTEX Lock;
    PEPROCESS Owner;
    PEPROCESS Target;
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
    // ObReferenceObjectByHandle(UserMode) must run in the originating caller's
    // handle table. A duplicated device handle also conveys no other opener's
    // process binding: this file object stays private to its original process.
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
    stack->FileObject->FsContext = context;
    return IntelLocalComplete(Irp, STATUS_SUCCESS, FILE_OPENED);
}

static VOID IntelLocalClearBinding(PINTEL_LOCAL_FILE_CONTEXT Context)
{
    PEPROCESS target;
    ExAcquireFastMutex(&Context->Lock);
    Context->CleanedUp = TRUE;
    target = Context->Target;
    Context->Target = NULL;
    ExReleaseFastMutex(&Context->Lock);
    if (target != NULL) {
        ObDereferenceObject(target);
    }
}

static NTSTATUS IntelLocalCleanup(PDEVICE_OBJECT DeviceObject, PIRP Irp)
{
    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(Irp);
    PINTEL_LOCAL_FILE_CONTEXT context = stack->FileObject == NULL ? NULL :
        (PINTEL_LOCAL_FILE_CONTEXT)stack->FileObject->FsContext;
    UNREFERENCED_PARAMETER(DeviceObject);

    if (context != NULL) {
        IntelLocalClearBinding(context);
    }
    return IntelLocalComplete(Irp, STATUS_SUCCESS, 0);
}

static NTSTATUS IntelLocalClose(PDEVICE_OBJECT DeviceObject, PIRP Irp)
{
    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(Irp);
    PINTEL_LOCAL_FILE_CONTEXT context = stack->FileObject == NULL ? NULL :
        (PINTEL_LOCAL_FILE_CONTEXT)stack->FileObject->FsContext;
    UNREFERENCED_PARAMETER(DeviceObject);

    // The I/O manager issues CLOSE after the file object's outstanding IRPs
    // have completed. CLEANUP may race them, so it only clears the locked
    // binding; the context itself is released here.
    if (context != NULL) {
        stack->FileObject->FsContext = NULL;
        IntelLocalClearBinding(context);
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

static NTSTATUS IntelLocalReferenceTarget(
    PINTEL_LOCAL_FILE_CONTEXT Context, PEPROCESS *Process)
{
    NTSTATUS status = STATUS_SUCCESS;
    *Process = NULL;
    ExAcquireFastMutex(&Context->Lock);
    if (Context->CleanedUp) {
        status = STATUS_FILE_CLOSED;
    } else if (Context->Target == NULL) {
        status = STATUS_INVALID_DEVICE_STATE;
    } else {
        *Process = Context->Target;
        ObReferenceObject(*Process);
    }
    ExReleaseFastMutex(&Context->Lock);
    return status;
}

static NTSTATUS IntelLocalBind(
    PINTEL_LOCAL_FILE_CONTEXT Context, PVOID Buffer, ULONG InputBytes)
{
    INTEL_LOCAL_BIND_REQUEST request;
    PEPROCESS process = NULL;
    PEPROCESS previous = NULL;
    NTSTATUS status;

    if (InputBytes != sizeof(request) || Buffer == NULL) {
        return STATUS_INVALID_BUFFER_SIZE;
    }
    RtlCopyMemory(&request, Buffer, sizeof(request));
    if (request.Version != INTEL_LOCAL_PROTOCOL_VERSION) {
        return STATUS_REVISION_MISMATCH;
    }
    if (request.Reserved != 0 ||
        (LONG_PTR)(ULONG_PTR)request.ProcessHandle <= 0) {
        // Reject null, pseudo and kernel handles. A real process handle must
        // already have PROCESS_VM_READ in this user caller's handle table.
        return STATUS_INVALID_HANDLE;
    }
    status = ObReferenceObjectByHandle(
        (HANDLE)(ULONG_PTR)request.ProcessHandle, PROCESS_VM_READ,
        *PsProcessType, UserMode, (PVOID *)&process, NULL);
    if (!NT_SUCCESS(status)) {
        return status;
    }
    status = PsAcquireProcessExitSynchronization(process);
    if (!NT_SUCCESS(status)) {
        ObDereferenceObject(process);
        return status;
    }
    PsReleaseProcessExitSynchronization(process);

    ExAcquireFastMutex(&Context->Lock);
    if (Context->CleanedUp) {
        status = STATUS_FILE_CLOSED;
    } else {
        previous = Context->Target;
        Context->Target = process;
        process = NULL; // Transfer the validated reference to this file object.
        status = STATUS_SUCCESS;
    }
    ExReleaseFastMutex(&Context->Lock);
    if (previous != NULL) {
        ObDereferenceObject(previous);
    }
    if (process != NULL) {
        ObDereferenceObject(process);
    }
    return status;
}

static NTSTATUS IntelLocalReadItem(
    const INTEL_LOCAL_READ_REQUEST *Request, PUCHAR Destination)
{
    MM_COPY_ADDRESS source;
    SIZE_T copied = 0;
    ULONG_PTR highestUser = (ULONG_PTR)MmHighestUserAddress;
    NTSTATUS status;

    if (Request->Reserved != 0 || Request->Size == 0 ||
        Request->Address == 0 || Request->Address > highestUser ||
        (SIZE_T)(Request->Size - 1u) > highestUser - Request->Address) {
        return STATUS_INVALID_PARAMETER;
    }
    source.VirtualAddress = (PVOID)(ULONG_PTR)Request->Address;
    status = MmCopyMemory(Destination, source, Request->Size,
        MM_COPY_MEMORY_VIRTUAL, &copied);
    if (status != STATUS_SUCCESS || copied != Request->Size) {
        // Do not expose bytes from a partial copy, even if MmCopyMemory wrote
        // a readable prefix before discovering a guard or unmapped page.
        RtlZeroMemory(Destination, Request->Size);
        return NT_SUCCESS(status) ? STATUS_PARTIAL_COPY : status;
    }
    return STATUS_SUCCESS;
}

static NTSTATUS IntelLocalReadBatch(
    PINTEL_LOCAL_FILE_CONTEXT Context, PVOID Buffer,
    ULONG InputBytes, ULONG OutputBytes, ULONG_PTR *ReturnedBytes)
{
    INTEL_LOCAL_BATCH_HEADER header;
    INTEL_LOCAL_READ_REQUEST *requests;
    INTEL_LOCAL_READ_RESULT *results;
    PEPROCESS process = NULL;
    PUCHAR data;
    SIZE_T requestBytes;
    SIZE_T totalBytes;
    ULONG i;
    NTSTATUS status;
    KAPC_STATE attachState;

    if (Buffer == NULL || InputBytes < sizeof(header)) {
        return STATUS_INVALID_BUFFER_SIZE;
    }
    RtlCopyMemory(&header, Buffer, sizeof(header));
    if (header.Version != INTEL_LOCAL_PROTOCOL_VERSION) {
        return STATUS_REVISION_MISMATCH;
    }
    if (header.Count == 0 || header.Count > INTEL_LOCAL_MAX_REQUESTS) {
        return STATUS_INVALID_PARAMETER;
    }
    requestBytes = (SIZE_T)header.Count * sizeof(*requests);
    if (InputBytes != sizeof(header) + requestBytes) {
        return STATUS_INVALID_BUFFER_SIZE;
    }
    requests = ExAllocatePool2(POOL_FLAG_NON_PAGED,
        requestBytes, INTEL_LOCAL_REQUEST_TAG);
    if (requests == NULL) {
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    // METHOD_BUFFERED aliases input and output. Preserve the full validated
    // request array before zeroing or populating any output byte.
    RtlCopyMemory(requests, (PUCHAR)Buffer + sizeof(header), requestBytes);
    totalBytes = sizeof(header) + (SIZE_T)header.Count * sizeof(*results);
    for (i = 0; i < header.Count; ++i) {
        if (requests[i].Size > INTEL_LOCAL_MAX_TRANSFER - totalBytes) {
            ExFreePoolWithTag(requests, INTEL_LOCAL_REQUEST_TAG);
            return STATUS_INVALID_BUFFER_SIZE;
        }
        totalBytes += requests[i].Size;
    }
    if (OutputBytes < totalBytes) {
        ExFreePoolWithTag(requests, INTEL_LOCAL_REQUEST_TAG);
        return STATUS_BUFFER_TOO_SMALL;
    }
    RtlZeroMemory(Buffer, totalBytes);
    RtlCopyMemory(Buffer, &header, sizeof(header));
    results = (INTEL_LOCAL_READ_RESULT *)((PUCHAR)Buffer + sizeof(header));
    data = (PUCHAR)results + (SIZE_T)header.Count * sizeof(*results);

    status = IntelLocalReferenceTarget(Context, &process);
    if (NT_SUCCESS(status)) {
        status = PsAcquireProcessExitSynchronization(process);
        if (NT_SUCCESS(status)) {
            // All allocation, handle checks and output-size validation happened
            // before attaching. Exit synchronization keeps the address space
            // alive; the object reference alone would not do that.
            KeStackAttachProcess(process, &attachState);
            __try {
                for (i = 0; i < header.Count; ++i) {
                    NTSTATUS itemStatus = IntelLocalReadItem(&requests[i], data);
                    results[i].Status = itemStatus;
                    results[i].BytesRead = itemStatus == STATUS_SUCCESS ?
                        requests[i].Size : 0;
                    data += requests[i].Size;
                }
            } __finally {
                KeUnstackDetachProcess(&attachState);
                PsReleaseProcessExitSynchronization(process);
            }
        } else {
            for (i = 0; i < header.Count; ++i) {
                results[i].Status = status;
            }
        }
        ObDereferenceObject(process);
    } else {
        for (i = 0; i < header.Count; ++i) {
            results[i].Status = status;
        }
    }
    ExFreePoolWithTag(requests, INTEL_LOCAL_REQUEST_TAG);
    *ReturnedBytes = totalBytes;
    // Transport success allows the caller to inspect each item's NTSTATUS.
    return STATUS_SUCCESS;
}

static NTSTATUS IntelLocalDeviceControl(PDEVICE_OBJECT DeviceObject, PIRP Irp)
{
    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(Irp);
    PINTEL_LOCAL_FILE_CONTEXT context = stack->FileObject == NULL ? NULL :
        (PINTEL_LOCAL_FILE_CONTEXT)stack->FileObject->FsContext;
    ULONG inputBytes = stack->Parameters.DeviceIoControl.InputBufferLength;
    ULONG outputBytes = stack->Parameters.DeviceIoControl.OutputBufferLength;
    PVOID buffer = Irp->AssociatedIrp.SystemBuffer;
    ULONG_PTR returnedBytes = 0;
    NTSTATUS status;
    UNREFERENCED_PARAMETER(DeviceObject);

    if (KeGetCurrentIrql() != PASSIVE_LEVEL || context == NULL ||
        !IntelLocalIsCaller(Irp, context->Owner)) {
        return IntelLocalComplete(Irp, STATUS_ACCESS_DENIED, 0);
    }
    if (inputBytes > INTEL_LOCAL_MAX_TRANSFER ||
        outputBytes > INTEL_LOCAL_MAX_TRANSFER) {
        return IntelLocalComplete(Irp, STATUS_INVALID_BUFFER_SIZE, 0);
    }
    status = IntelLocalCheckOpen(context);
    if (!NT_SUCCESS(status)) {
        return IntelLocalComplete(Irp, status, 0);
    }
    switch (stack->Parameters.DeviceIoControl.IoControlCode) {
    case INTEL_LOCAL_IOCTL_QUERY:
        if (inputBytes != 0 || outputBytes < sizeof(INTEL_LOCAL_QUERY_REPLY) ||
            buffer == NULL) {
            status = STATUS_INVALID_BUFFER_SIZE;
        } else {
            INTEL_LOCAL_QUERY_REPLY reply = { 0 };
            reply.Version = INTEL_LOCAL_PROTOCOL_VERSION;
            reply.StructBytes = sizeof(reply);
            reply.Capabilities = INTEL_LOCAL_CAP_READ_BATCH |
                INTEL_LOCAL_CAP_BACKEND_STATUS;
            reply.MaxRequests = INTEL_LOCAL_MAX_REQUESTS;
            reply.MaxTransfer = INTEL_LOCAL_MAX_TRANSFER;
            RtlCopyMemory(buffer, &reply, sizeof(reply));
            returnedBytes = sizeof(reply);
            status = STATUS_SUCCESS;
        }
        break;
    case INTEL_LOCAL_IOCTL_QUERY_BACKEND:
        if (inputBytes != 0 || outputBytes < sizeof(INTEL_LOCAL_BACKEND_REPLY) ||
            buffer == NULL) {
            status = STATUS_INVALID_BUFFER_SIZE;
        } else {
            INTEL_LOCAL_BACKEND_REPLY reply;
            IntelLocalBackendQuery(&reply);
            RtlCopyMemory(buffer, &reply, sizeof(reply));
            returnedBytes = sizeof(reply);
            status = STATUS_SUCCESS;
        }
        break;
    case INTEL_LOCAL_IOCTL_BIND:
        if (outputBytes != 0) {
            status = STATUS_INVALID_BUFFER_SIZE;
        } else {
            status = IntelLocalBackendReadyStatus();
            if (NT_SUCCESS(status)) {
                status = IntelLocalBind(context, buffer, inputBytes);
            }
        }
        break;
    case INTEL_LOCAL_IOCTL_READ_BATCH:
        status = IntelLocalBackendReadyStatus();
        if (NT_SUCCESS(status)) {
            status = IntelLocalReadBatch(context, buffer,
                inputBytes, outputBytes, &returnedBytes);
        }
        break;
    default:
        status = STATUS_INVALID_DEVICE_REQUEST;
        break;
    }
    if (!NT_SUCCESS(status) && buffer != NULL && outputBytes != 0) {
        RtlZeroMemory(buffer, outputBytes);
    }
    return IntelLocalComplete(Irp, status, returnedBytes);
}

NTSTATUS DriverEntry(PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath)
{
    UNICODE_STRING deviceName;
    UNICODE_STRING linkName;
    UNICODE_STRING security;
    PDEVICE_OBJECT device = NULL;
    NTSTATUS status;
    ULONG i;

    RtlInitUnicodeString(&deviceName, INTEL_LOCAL_NT_DEVICE_NAME);
    RtlInitUnicodeString(&linkName, INTEL_LOCAL_DOS_DEVICE_NAME);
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
        INTEL_LOCAL_DEVICE_TYPE, FILE_DEVICE_SECURE_OPEN, FALSE,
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
    // DriverEntry synchronously on the loader thread. QUERY_BACKEND reports
    // completion, and BIND/READ_BATCH stay gated until the backend is active.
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
