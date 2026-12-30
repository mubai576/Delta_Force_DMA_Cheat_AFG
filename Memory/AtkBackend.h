#pragma once

#include <string>
#include <vector>

// ATK driver adaptation (D:\Project\driver\ATKF1 runtime).
//
// The ATK kernel driver only exposes physical memory (plus hooks/lifecycle).
// Its user-mode distribution ships:
//   * ATKd.exe                    local agent that owns the driver handle
//   * ATK.dll                     unified client library (pipe / MsQuic / L2)
//   * leechcore_device_atk.dll    LeechCore device provider backed by ATK.dll
//
// This backend reuses the MemProcFS/VMM virtual-memory stack through
// leechcore_device_atk.dll. In local/QUIC/L2 modes the adapter reaches the
// driver through ATKd.exe; in VMCALL mode the adapter and AFG's direct data
// path both use ATK.dll's ATKConnectVmExit export, so physical reads stay on
// the authenticated VMCALL/VMEXIT mailbox without an ATKd IOCTL fallback.
// Process/module discovery, DTB handling and scatter keep using VMMDLL.
//
// Supported ATK channels via the LeechCore device spec:
//   * atk                                  local named pipe
//   * atk://quic=HOST:PORT[,name=,id=...]  LAN MsQuic (TLS 1.3 / UDP)
//   * atk://l2=<mac|auto>,backend=npcap     L2 Ethernet via Npcap (wpcap.dll)
//   * atk://transport=vmcall               authenticated direct VMCALL/VMEXIT (ATKConnectVmExit)
// ATK 设备串与运行库管理：校验本地管道、QUIC、L2 和 VMCALL 四种模式，并准备 VMM 初始化参数。
namespace atk_backend {

// LeechCore device spec for a locally running ATK agent (named pipe).
inline constexpr const char* kDefaultDeviceSpec = "atk";

// Canonical device spec for ATKd-managed sessions whose AFG functional calls
// use the authenticated VMCALL transport.
inline constexpr const char* kDefaultVmcallDeviceSpec =
    "atk://transport=vmcall";

// Connection modes exposed by the AFG driver selection page.
enum class Mode { Local, Quic, L2, Vmcall };

// Classifies a valid ATK device spec into one of the four modes.
// Returns false when spec is not a valid ATK LeechCore device spec.
bool ClassifyDeviceSpec(const char* spec, Mode* mode);
bool ModeMatchesDeviceSpec(Mode mode, const char* spec);

// Stable config/label names for a mode: "local"/"quic"/"l2"/"vmcall" and
// "ATK Local"/"ATK QUIC"/"ATK L2"/"ATK VMCALL".
const char* ModeKey(Mode mode);
const char* ModeLabel(Mode mode);
// Human-readable label for the currently selected device spec.
const char* ActiveModeLabel();

// Returns true when spec selects the ATK LeechCore device provider:
// "atk", "atk:...", "atk/..." or "atk://...". LeechCore copies the
// device spec into a 260-byte buffer, so longer strings are rejected.
bool IsAtkDeviceSpec(const char* spec);

// Validates and stores the device spec used by BuildVmmArgs(). On failure the
// previous spec is kept and a human-readable error is written to error.
bool SetDeviceSpec(const char* spec, std::string* error);

// Current ATK LeechCore device spec (default: "atk").
const std::string& DeviceSpec();

// Arguments for VMMDLL_Initialize when the ATK backend is selected.
std::vector<std::string> BuildVmmArgs();

// Loads ATK.dll and leechcore_device_atk.dll from the normal DLL search path
// (exe directory first). msquic.dll is required for QUIC specs; Npcap's
// wpcap.dll is required when an L2 spec explicitly selects backend=npcap.
// Existing loaded modules are reused; failures include the Win32 error.
bool LoadRuntime(std::string* error);

// Returns true when Npcap's wpcap.dll can be loaded and exports the libpcap
// entry points required by the ATK L2 adapter. Independent of the current
// device spec so it can be used to check the L2 environment up front.
bool IsNpcapAvailable();

// Ensures the Npcap runtime is ready for ATK L2. When wpcap.dll is missing,
// uses a local npcap*.exe installer when present (AFG_NPCAP_INSTALLER, exe
// directory, working directory) or downloads the official installer from
// npcap.com, verifies its Authenticode signature, launches it with
// /winpcap_mode=yes, waits for it to finish and re-checks availability.
// Returns true when Npcap is usable; otherwise writes a reason to error.
bool EnsureNpcap(std::string* error = nullptr);

}  // namespace atk_backend
