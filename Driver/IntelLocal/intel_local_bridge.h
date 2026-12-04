#pragma once
#include <ntifs.h>
#include <wdmsec.h>
#include "IntelLocalProtocol.h"

#ifndef PROCESS_VM_READ
#define PROCESS_VM_READ 0x0010u
#endif

// Exported by ntoskrnl on the supported Windows 10/11 x64 targets, but not
// declared by WDK 26100. Pair these around attach/copy to retain the process
// address space across exit; a PEPROCESS reference alone retains only the object.
NTKERNELAPI NTSTATUS NTAPI PsAcquireProcessExitSynchronization(PEPROCESS Process);
NTKERNELAPI VOID NTAPI PsReleaseProcessExitSynchronization(PEPROCESS Process);

// Lifecycle is owned by the bridge; the reference standalone entry is not run.
#include "intel_local_backend.h"
DRIVER_INITIALIZE DriverEntry;
