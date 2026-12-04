#pragma once
// Minimal host-only declarations for testing the lifecycle adapter without VMX
// or a loaded driver. These headers are used only by RunIntelLocalBackendTests.
#include <stdint.h>
#include <stddef.h>
#include <string.h>

typedef int32_t LONG;
typedef int32_t NTSTATUS;
typedef uint32_t ULONG;
typedef void VOID;
typedef void *PVOID;
typedef void *HANDLE;
typedef unsigned char BOOLEAN;
typedef struct _OBJECT_ATTRIBUTES { ULONG Attributes; } OBJECT_ATTRIBUTES;
typedef VOID (*PKSTART_ROUTINE)(PVOID);

#define FALSE 0
#define TRUE 1
#define PASSIVE_LEVEL 0
#define THREAD_ALL_ACCESS 0x1FFFFFu
#define OBJ_KERNEL_HANDLE 0x200u
#define STATUS_SUCCESS ((NTSTATUS)0)
#define STATUS_PENDING ((NTSTATUS)0x103)
#define STATUS_UNSUCCESSFUL ((NTSTATUS)0xC0000001u)
#define STATUS_NOT_SUPPORTED ((NTSTATUS)0xC00000BBu)
#define STATUS_DEVICE_NOT_READY ((NTSTATUS)0xC00000A3u)
#define STATUS_INVALID_DEVICE_STATE ((NTSTATUS)0xC0000184u)
#define STATUS_INSUFFICIENT_RESOURCES ((NTSTATUS)0xC000009Au)
#define NT_SUCCESS(status) ((NTSTATUS)(status) >= 0)
#define UNREFERENCED_PARAMETER(value) ((void)(value))
#define RtlZeroMemory(buffer, size) memset((buffer), 0, (size))
#define InitializeObjectAttributes(attributes, name, flags, root, security) \
    ((attributes)->Attributes = (flags))

LONG InterlockedExchange(volatile LONG *Target, LONG Value);
LONG InterlockedCompareExchange(volatile LONG *Target, LONG Value, LONG Expected);
ULONG KeGetCurrentIrql(VOID);
NTSTATUS PsCreateSystemThread(HANDLE *Thread, ULONG Access,
    OBJECT_ATTRIBUTES *Attributes, HANDLE Process, PVOID Client,
    PKSTART_ROUTINE Routine, PVOID Context);
NTSTATUS ZwClose(HANDLE Thread);
VOID PsTerminateSystemThread(NTSTATUS Status);
