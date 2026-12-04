# Intel local read bridge

This directory builds an unsigned, separately named `intel-local-backend.sys` from a copied Intel reference source tree. The original `Intel_sys` source and images are not changed. The bridge follows the shared `Memory/IntelLocalProtocol.h` ABI and exposes QUERY, QUERY_BACKEND, BIND and READ_BATCH. QUERY_BACKEND is a read-only lifecycle/status extension; it provides no backend controls.

From the repository root, use a process-scoped execution policy when the local PowerShell policy requires signed scripts:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Driver\IntelLocal\BuildIntelLocal.ps1
```

Defaults: Visual Studio 2022 Build Tools, WDK `10.0.26100.0`, and the sibling `Intel_sys` source directory. `-ReferenceSource`, `-VisualStudioRoot`, `-WdkRoot` and `-WdkVersion` can select equivalent installed inputs. The project/staging path must be ASCII for the reference batch toolchain. All generated inputs, objects, logs and outputs remain below this directory's `build` folder. Repeated builds overwrite their own staged copies; they do not delete directories.

Outputs:

- `build/intel-local-backend.sys`: unsigned x64 driver image.
- `build/build.log`: reference compiler/linker/PE verification output.
- `build/reference`: copied source and generated build batch.

The script copies the reference `inc` and `src` trees and derives its batch file. It prepends `#define DriverEntry IntelBackendCoreEntry` only to the copied `driver.c` to avoid an entry-point collision, adds `intel_local_bridge` and `intel_local_backend` to the copied module list, and renames the image output. The bridge does not call the renamed standalone entry: the lifecycle adapter calls the documented `tbshv.h` C ABI. It performs no signing, certificate changes, service installation or loading.

The bridge creates `\\.\IntelLocalReader` with a protected SYSTEM/Administrators DACL. Every IOCTL uses METHOD_BUFFERED and FILE_READ_DATA. BIND accepts a real caller-owned process handle with PROCESS_VM_READ, checked by ObReferenceObjectByHandle with UserMode; null/pseudo/kernel handles and PID-only binding are rejected. The device file object belongs to its original caller process, including when the device handle is duplicated into another process.

Each file object owns a locked process reference. CLEANUP clears the binding; CLOSE frees the context. A read takes its own reference and acquires process-exit synchronization before attach/copy/detach. The exit synchronization routines are ntoskrnl exports declared locally because WDK 26100 headers do not declare them; the image therefore depends on these Windows 10/11 x64 exports.

READ_BATCH validates the exact input length, request count and complete logical output size before reading. It accepts only nonempty ranges entirely at or below MmHighestUserAddress. It copies virtual user memory with MmCopyMemory and never exposes a partial result. Each failed item reports its NTSTATUS and BytesRead=0 and retains its zeroed Size-byte output slot. Complete output is bounded to 1 MiB and 256 requests; overflow is checked before adding item sizes. The bridge contains no physical-memory, page-table, hook or VMX control commands.

The lifecycle follows `Intel_sys/03-业务层接入/INTEGRATION.md`: complete device and dispatch setup first, create one kernel worker last, and invoke `TbsHvInit()` on that worker. The adapter uses the C ABI directly because this bridge is C; the reference `IHvBackend`/`HvIntel.cpp` interface belongs inside a kernel C++ driver, not the user-mode EXE. CPU VMX/EPT and topology validation remain in the reference C backend. The adapter additionally checks the Intel vendor before scheduling work.

DriverEntry returns immediately after the worker is created and the device initialization flag is cleared. QUERY and QUERY_BACKEND are available during startup; BIND and READ_BATCH return STATUS_DEVICE_NOT_READY until active. QUERY_BACKEND reports idle/starting/active/failed, backend kind, NTSTATUS and CPU count (zero until active). State is published with interlocked operations after its payload fields. Init is one-shot; a worker failure is latched and leaves a resident device for diagnostics. The C init ABI returns BOOLEAN, so that failure is reported as STATUS_UNSUCCESSFUL; reference diagnostics carry further details. Thread-creation failure occurs before any worker runs and is returned synchronously after removing the device/link.

DriverUnload remains NULL. After a worker starts, DriverEntry always returns success so the loader retains the image referenced by that thread and any launched cores. An asynchronous failure therefore differs from a failed service start. The bridge does not start the reference standalone entry's periodic test thread. Runtime behavior still requires testing after driver deployment; this build only produces the image.

Offline lifecycle tests (no VMX execution or driver loading):

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tests\RunIntelLocalBackendTests.ps1
```

The seven scenarios cover deferred execution/active state, init failure, inactive result, zero CPU count, thread-creation failure, non-Intel vendor and wrong IRQL. Client tests separately cover status polling and protocol validation. WDK compilation, linking and x64 PE verification validate the real driver headers and build inputs; host stubs validate only the adapter's lifecycle.
