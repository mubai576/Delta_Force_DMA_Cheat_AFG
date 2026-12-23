#pragma once

#include <string>
#include <vector>

// ATKF1 driver adaptation.
//
// The ATKF1 kernel driver only exposes physical memory (plus hooks/lifecycle).
// Its user-mode distribution ships:
//   * atkf1d.exe                   local agent that owns the driver handle
//   * atkf1.dll                    client library for the agent (pipe or QUIC)
//   * leechcore_device_atkf1.dll   LeechCore device provider backed by atkf1.dll
//
// This backend therefore reuses the existing MemProcFS/VMM virtual-memory
// stack: VMM -> leechcore.dll -> leechcore_device_atkf1.dll -> atkf1.dll ->
// atkf1d.exe -> \Device\Atkf1. Everything above the physical device layer
// (process/module discovery, DTB handling, scatter, registry, PDB helpers)
// keeps using the same VMMDLL paths as the FPGA DMA backend.
namespace atkf1_backend {

// LeechCore device spec for a locally running ATKF1 agent (named pipe).
inline constexpr const char* kDefaultDeviceSpec = "atkf1";

// Returns true when spec selects the ATKF1 LeechCore device provider:
// "atkf1", "atkf1:...", "atkf1/..." or "atkf1://...". LeechCore copies the
// device spec into a 260-byte buffer, so longer strings are rejected.
bool IsAtkf1DeviceSpec(const char* spec);

// Validates and stores the device spec used by BuildVmmArgs(). On failure the
// previous spec is kept and a human-readable error is written to error.
bool SetDeviceSpec(const char* spec, std::string* error);

// Current ATKF1 LeechCore device spec (default: "atkf1").
const std::string& DeviceSpec();

// Arguments for VMMDLL_Initialize when the ATKF1 backend is selected.
std::vector<std::string> BuildVmmArgs();

// Loads atkf1.dll and leechcore_device_atkf1.dll from the normal DLL search
// path (exe directory first). msquic.dll is also required for QUIC specs.
// Existing loaded modules are reused; failures include the Win32 error.
bool LoadRuntime(std::string* error);

}  // namespace atkf1_backend
