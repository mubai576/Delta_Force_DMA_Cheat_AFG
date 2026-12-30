#pragma once

#include <cstddef>
#include <cstdint>

namespace atk_feature {

using AtkClient = void*;

struct AtkResult {
    std::uint32_t transport_error;
    std::uint32_t wire_status;
    std::int32_t kernel_ntstatus;
    std::uint32_t win32_error;
    std::uint64_t request_id;
};

struct AtkConnectOptions {
    std::uint32_t struct_size;
    std::uint32_t timeout_ms;
    const wchar_t* pipe_name;
    std::uint32_t reserved0;
    std::uint32_t reserved1;
};

struct AtkQuicConnectOptions {
    std::uint32_t struct_size;
    std::uint16_t port;
    std::uint16_t reserved0;
    const char* host;
    const char* client_id;
    const char* client_name;
    const wchar_t* server_cert_thumbprint;
    std::uint32_t requested_perms;
    std::uint32_t connect_timeout_ms;
    std::uint32_t approval_timeout_ms;
    std::uint32_t reserved1;
};

struct AtkAdminLifecycleResp {
    std::uint32_t magic;
    std::uint32_t version;
    std::uint32_t opcode;
    std::uint32_t struct_size;
    std::uint64_t request_id;
    std::int32_t op_status;
    std::uint32_t flags;
    std::uint32_t lifecycle_state;
    std::uint32_t reserved;
};

struct AtkInputConfig {
    std::uint32_t flags;
    std::uint32_t default_max_step_x;
    std::uint32_t default_max_step_y;
    std::uint32_t default_mouse_ttl_ms;
    std::uint32_t default_key_ttl_ms;
    std::uint32_t max_append_per_call;
    std::uint32_t reserved0;
    std::uint32_t reserved1;
};

struct AtkInputStatus {
    std::uint32_t enabled;
    std::uint32_t mouse_hook_active;
    std::uint32_t keyboard_hook_active;
    std::uint32_t pending_mouse_events;
    std::uint32_t pending_key_events;
    std::int32_t pending_rem_x;
    std::int32_t pending_rem_y;
    std::uint32_t reserved0;
    std::uint64_t mouse_hook_id;
    std::uint64_t keyboard_hook_id;
    std::uint64_t mouse_callback_address;
    std::uint64_t keyboard_callback_address;
    std::uint64_t real_mouse_callbacks;
    std::uint64_t real_key_callbacks;
    std::uint64_t mouse_mixed_events;
    std::uint64_t key_mixed_events;
    std::uint64_t mouse_expired_events;
    std::uint64_t key_expired_events;
    std::uint64_t dropped_events;
    AtkInputConfig config;
};

struct AtkInputEvent {
    std::uint32_t kind;
    std::uint32_t flags;
    std::int32_t delta_x;
    std::int32_t delta_y;
    std::uint16_t button_flags;
    std::int16_t button_data;
    std::uint16_t make_code;
    std::uint16_t key_flags;
    std::uint16_t max_step_x;
    std::uint16_t max_step_y;
    std::uint32_t ttl_ms;
};

struct AtkScreenProtectParams {
    std::uint32_t struct_size;
    std::uint32_t target_pid;
    std::uint64_t process_create_time;
    std::uint64_t hwnd;
    std::uint32_t session_id;
    std::uint32_t required_affinity;
    std::uint32_t mpo_mode;
    std::uint32_t window_flags;
};

struct AtkScreenTargetStatus {
    std::uint64_t hook_id;
    std::uint64_t resolved_va;
    std::uint64_t hit_count;
    std::uint64_t blocked_count;
    std::uint32_t kind;
    std::uint32_t action;
    std::uint32_t active;
    std::uint32_t session_id;
    char module_name[128];
};

struct AtkScreenGuardSummary {
    std::uint32_t struct_size;
    std::uint32_t guard_armed;
    std::uint32_t vt_enabled;
    std::uint32_t active_targets;
    std::uint32_t total_windows;
    std::uint32_t returned_windows;
    std::uint32_t guard_session_id;
    std::uint32_t reserved;
    std::uint64_t total_guard_hits;
    std::uint64_t total_blocked_attempts;
    AtkScreenTargetStatus targets[4];
};

struct AtkScreenWindowInfo {
    std::uint64_t hwnd;
    std::uint64_t process_create_time;
    std::uint32_t target_pid;
    std::uint32_t session_id;
    std::uint32_t required_affinity;
    std::uint32_t mpo_mode;
    std::uint32_t flags;
    std::uint32_t active;
    std::uint64_t guard_hits;
    std::uint64_t blocked_attempts;
    std::uint32_t last_tamper_pid;
    std::uint32_t last_tamper_affinity;
    std::uint64_t last_tamper_tsc;
    std::uint64_t reserved;
};

struct AtkScreenGuardCtrlResp {
    std::uint32_t magic;
    std::uint32_t version;
    std::uint32_t opcode;
    std::uint32_t struct_size;
    std::uint64_t request_id;
    std::int32_t op_status;
    std::uint32_t flags;
    std::uint32_t guard_armed;
    std::uint32_t active_targets;
    std::uint32_t protected_windows;
    std::uint32_t reserved;
    std::uint64_t total_blocked_attempts;
};

struct AtkProtectProcInfo {
    std::uint32_t pid;
    std::uint32_t flags;
    std::uint64_t process_create_time;
    std::uint32_t xo_page_count;
    std::uint32_t reserved;
    std::uint64_t xo_read_spoof_hits;
    std::uint64_t reserved1;
};

struct AtkProtectStatus {
    std::uint32_t active_hooks_mask;
    std::uint32_t xo_gateway_hooks_mask;
    std::uint32_t protected_process_count;
    std::uint32_t protected_xo_page_count;
    std::uint64_t hook_id_nt_open_process;
    std::uint64_t hook_id_mm_copy_virtual_memory;
    std::uint64_t hook_id_nt_read_virtual_memory;
    std::uint64_t hook_id_nt_query_sys_info;
    std::uint64_t blocked_open_count;
    std::uint64_t blocked_read_count;
    std::uint64_t blocked_write_count;
    std::uint64_t hidden_query_count;
    std::uint64_t xo_read_spoof_count;
    AtkProtectProcInfo processes[16];
};

static_assert(sizeof(AtkResult) == 24, "ATK_RESULT ABI mismatch");
static_assert(sizeof(AtkConnectOptions) == 24, "ATK_CONNECT_OPTIONS ABI mismatch");
static_assert(sizeof(AtkQuicConnectOptions) == 56,
              "ATK_QUIC_CONNECT_OPTIONS ABI mismatch");
static_assert(sizeof(AtkAdminLifecycleResp) == 40,
              "ATK_ADMIN_LIFECYCLE_RESP ABI mismatch");
static_assert(sizeof(AtkInputConfig) == 32, "ATK_INPUT_CONFIG ABI mismatch");
static_assert(sizeof(AtkInputStatus) == 152, "ATK_INPUT_STATUS_DATA ABI mismatch");
static_assert(sizeof(AtkInputEvent) == 32, "ATK_INPUT_EVENT ABI mismatch");
static_assert(sizeof(AtkScreenProtectParams) == 40,
              "ATK_SCREEN_PROTECT_PARAMS ABI mismatch");
static_assert(sizeof(AtkScreenTargetStatus) == 176,
              "ATK_SG_TARGET_STATUS ABI mismatch");
static_assert(sizeof(AtkScreenGuardSummary) == 752,
              "ATK_SCREEN_GUARD_SUMMARY ABI mismatch");
static_assert(sizeof(AtkScreenWindowInfo) == 80,
              "ATK_SG_WINDOW_INFO ABI mismatch");
static_assert(sizeof(AtkScreenGuardCtrlResp) == 56,
              "ATK_SCREEN_GUARD_CTRL_RESP ABI mismatch");
static_assert(sizeof(AtkProtectProcInfo) == 40,
              "ATK_PROTECT_PROC_INFO ABI mismatch");
static_assert(sizeof(AtkProtectStatus) == 728,
              "ATK_PROTECT_STATUS_DATA ABI mismatch");
static_assert(offsetof(AtkScreenGuardSummary, targets) == 48,
              "ATK_SCREEN_GUARD_SUMMARY Targets offset mismatch");
static_assert(offsetof(AtkProtectStatus, processes) == 88,
              "ATK_PROTECT_STATUS_DATA Processes offset mismatch");

}  // namespace atk_feature
