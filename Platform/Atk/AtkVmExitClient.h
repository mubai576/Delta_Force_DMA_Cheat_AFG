#pragma once

#include "AtkFeatureWire.h"
#include "../../Memory/AtkChainWire.h"
#include "../../Memory/AtkThreadXStateWire.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace atk_vmexit {

// Keeps the shared authenticated VMEXIT client alive for components that
// retain the raw ATK_CLIENT pointer (for example ATKEventHubCreate).
struct ClientLease {
    std::shared_ptr<void> owner;
    atk_feature::AtkClient client = nullptr;

    explicit operator bool() const noexcept { return client != nullptr; }
};

bool AcquireClientLease(ClientLease* out_lease,
                        atk_feature::AtkResult* out_failure = nullptr);

// All entry points below use the VMCALL/VMEXIT client created by ATK.dll's
// ATKConnectVmExit export. Management operations stay on the normal ATKd
// connection; the functions in this file only carry the data plane and the
// functional feature opcodes over the VMEXIT mailbox.

// Reads physical memory through the authenticated VMEXIT mailbox. Large reads
// are split to the VMEXIT mailbox limit; there is no ATKd/IOCTL fallback.
atk_feature::AtkResult ReadPhysical(
    std::uint64_t physical_address,
    void* output,
    std::uint32_t byte_count,
    std::uint32_t* out_bytes_transferred = nullptr);

// Executes one READ_CHAIN batch through ATK.dll's ATKReadChainBatch export on
// the VMEXIT client. Callers keep each batch inside the VMEXIT mailbox budget
// (64 items / 64 KiB total response). <items> and <results> use the ATK chain
// layout mirrored in AtkChainWire.h.
bool ReadChainBatch(
    const atk_chain::Item* items,
    std::size_t count,
    atk_chain::Result* results);

// Checks whether ATKd has published a non-zero VmExitAuthToken. This does not
// enable VT, start ATKd, or otherwise change driver management state.
bool HasAuthToken();
bool Probe(std::string* error = nullptr);
void InvalidateAuthTokenCache();

// ATK feature API adapters. The client parameter is intentionally ignored so
// these functions can replace ATK.dll feature exports without changing callers.
atk_feature::AtkResult __stdcall InputEnable(
    atk_feature::AtkClient client,
    const atk_feature::AtkInputConfig* config,
    std::uint64_t mouse_callback_override,
    std::uint64_t key_callback_override,
    atk_feature::AtkInputStatus* out_status);
atk_feature::AtkResult __stdcall InputDisable(
    atk_feature::AtkClient client,
    atk_feature::AtkInputStatus* out_status);
atk_feature::AtkResult __stdcall InputConfigure(
    atk_feature::AtkClient client,
    const atk_feature::AtkInputConfig* config,
    atk_feature::AtkInputStatus* out_status);
atk_feature::AtkResult __stdcall InputClear(
    atk_feature::AtkClient client,
    std::uint32_t clear_mask,
    atk_feature::AtkInputStatus* out_status);
atk_feature::AtkResult __stdcall InputQueryStatus(
    atk_feature::AtkClient client,
    atk_feature::AtkInputStatus* out_status);
atk_feature::AtkResult __stdcall InputSubmit(
    atk_feature::AtkClient client,
    std::uint32_t event_count,
    const atk_feature::AtkInputEvent* events,
    std::uint32_t* out_accepted,
    std::uint32_t* out_rejected);

atk_feature::AtkResult __stdcall ScreenProtectWindow(
    atk_feature::AtkClient client,
    const atk_feature::AtkScreenProtectParams* params,
    atk_feature::AtkScreenGuardCtrlResp* out_response);
atk_feature::AtkResult __stdcall ScreenUnprotectWindow(
    atk_feature::AtkClient client,
    std::uint64_t hwnd,
    std::uint32_t target_pid,
    atk_feature::AtkScreenGuardCtrlResp* out_response);
atk_feature::AtkResult __stdcall ScreenClearWindows(
    atk_feature::AtkClient client,
    std::uint32_t target_pid,
    atk_feature::AtkScreenGuardCtrlResp* out_response);
atk_feature::AtkResult __stdcall ScreenGuardQuery(
    atk_feature::AtkClient client,
    atk_feature::AtkScreenGuardSummary* out_summary,
    atk_feature::AtkScreenWindowInfo* out_windows,
    std::uint32_t max_windows);

atk_feature::AtkResult __stdcall ProtectEnableHooks(
    atk_feature::AtkClient client,
    std::uint32_t hook_mask,
    std::uint32_t nt_read_virtual_memory_ssn,
    std::uint64_t nt_read_virtual_memory_override,
    atk_feature::AtkProtectStatus* out_status);
atk_feature::AtkResult __stdcall ProtectDisableHooks(
    atk_feature::AtkClient client,
    atk_feature::AtkProtectStatus* out_status);
atk_feature::AtkResult __stdcall ProtectAddProcess(
    atk_feature::AtkClient client,
    std::uint32_t target_pid,
    std::uint32_t process_flags,
    std::uint32_t max_xo_pages,
    atk_feature::AtkProtectStatus* out_status);
atk_feature::AtkResult __stdcall ProtectRemoveProcess(
    atk_feature::AtkClient client,
    std::uint32_t target_pid,
    atk_feature::AtkProtectStatus* out_status);
atk_feature::AtkResult __stdcall ProtectClear(
    atk_feature::AtkClient client,
    atk_feature::AtkProtectStatus* out_status);
atk_feature::AtkResult __stdcall ProtectQueryStatus(
    atk_feature::AtkClient client,
    atk_feature::AtkProtectStatus* out_status);

atk_xstate::WireResult __stdcall QueryThreadContext(
    void* client,
    const atk_xstate::WireQuery* query,
    atk_xstate::WireThreadEntry* out_entries,
    atk_xstate::WirePageInfo* out_page_info);
atk_xstate::WireResult __stdcall ProbeInstall(
    void* client,
    std::uint32_t target_pid,
    std::uint64_t target_address,
    std::uint32_t register_mask,
    std::uint64_t* out_hook_id);
atk_xstate::WireResult __stdcall ProbeRemove(
    void* client,
    std::uint64_t hook_id);
atk_xstate::WireResult __stdcall CaptureInstall(
    void* client,
    const atk_xstate::WireCaptureInstallParams* params,
    std::uint64_t* out_capture_id);
atk_xstate::WireResult __stdcall CaptureRemove(
    void* client,
    std::uint64_t capture_id);
atk_xstate::WireResult __stdcall CaptureClear(
    void* client,
    std::uint64_t capture_id);
atk_xstate::WireResult __stdcall CapturePoll(
    void* client,
    const atk_xstate::WireCapturePollParams* params,
    void* out_buffer,
    std::uint32_t buffer_bytes,
    atk_xstate::WireCapturePollInfo* out_info);

}  // namespace atk_vmexit
