#pragma once

#include <cstdint>

namespace atk_features {

inline constexpr std::uint32_t kInputCfgHidOnly = 1u << 0;
inline constexpr std::uint32_t kInputCfgEnableMouse = 1u << 1;
inline constexpr std::uint32_t kInputCfgEnableKeyboard = 1u << 2;
inline constexpr std::uint32_t kInputCfgProportionalSmooth = 1u << 3;
inline constexpr std::uint32_t kInputCfgStrictAll = 1u << 4;
inline constexpr std::uint32_t kInputCfgListenKeyboard = 1u << 5;
inline constexpr std::uint32_t kInputCfgListenMouseButton = 1u << 6;

// ATK_INPUT_EVENT.Flags / TtlMs 与按钮位定义（与 ATK_abi.h 对齐）。
inline constexpr std::uint32_t kInputEvtResetSmooth = 1u << 0;
inline constexpr std::uint32_t kInputTtlInfinite = 0xFFFFFFFFu;

inline constexpr std::uint16_t kMouseBtnLeftDown = 0x0001u;
inline constexpr std::uint16_t kMouseBtnLeftUp = 0x0002u;
inline constexpr std::uint16_t kMouseBtnRightDown = 0x0004u;
inline constexpr std::uint16_t kMouseBtnRightUp = 0x0008u;
inline constexpr std::uint16_t kMouseBtnMiddleDown = 0x0010u;
inline constexpr std::uint16_t kMouseBtnMiddleUp = 0x0020u;
inline constexpr std::uint16_t kMouseBtnX1Down = 0x0040u;
inline constexpr std::uint16_t kMouseBtnX1Up = 0x0080u;
inline constexpr std::uint16_t kMouseBtnX2Down = 0x0100u;
inline constexpr std::uint16_t kMouseBtnX2Up = 0x0200u;
inline constexpr std::uint16_t kMouseReleaseMask =
    kMouseBtnLeftUp | kMouseBtnRightUp | kMouseBtnMiddleUp |
    kMouseBtnX1Up | kMouseBtnX2Up;
inline constexpr std::uint16_t kKeyReleaseFlag = 0x0001u;

inline constexpr std::uint32_t kProtectHookNtOpenProcess = 1u << 0;
inline constexpr std::uint32_t kProtectHookMmCopyVirtualMemory = 1u << 1;
inline constexpr std::uint32_t kProtectHookNtReadVirtualMemory = 1u << 2;
inline constexpr std::uint32_t kProtectHookNtQuerySystemInformation = 1u << 3;
inline constexpr std::uint32_t kProtectHookAll = 0x0Fu;

inline constexpr std::uint32_t kProtectFlagBlockOpen = 1u << 0;
inline constexpr std::uint32_t kProtectFlagDenyAllOpen = 1u << 1;
inline constexpr std::uint32_t kProtectFlagBlockRead = 1u << 2;
inline constexpr std::uint32_t kProtectFlagBlockWrite = 1u << 3;
inline constexpr std::uint32_t kProtectFlagHideQuery = 1u << 4;
inline constexpr std::uint32_t kProtectFlagXoMainModule = 1u << 5;
inline constexpr std::uint32_t kProtectFlagHideKernelQuery = 1u << 6;
inline constexpr std::uint32_t kProtectFlagKnownMask = 0x7Fu;
inline constexpr std::uint32_t kProtectDefaultFlags =
    kProtectFlagBlockOpen | kProtectFlagBlockRead | kProtectFlagHideQuery |
    kProtectFlagXoMainModule;
inline constexpr std::uint32_t kProtectDefaultMaxXoPages = 256u;
inline constexpr std::uint32_t kProtectMaxXoPages = 1024u;

inline constexpr std::uint32_t kScreenFlagLockAffinity = 1u << 0;
inline constexpr std::uint32_t kScreenFlagDenyTamper = 1u << 1;
inline constexpr std::uint32_t kScreenFlagAllowOwner = 1u << 2;
inline constexpr std::uint32_t kScreenFlagKnownMask = 0x07u;
inline constexpr std::uint32_t kWdaExcludeFromCapture = 0x11u;
inline constexpr std::uint32_t kMpoWin32Wda = 1u;
inline constexpr std::uint32_t kMpoMaxMode = 4u;

struct HidSettings {
    bool enabled = false;
    bool mouse = true;
    bool keyboard = false;
    bool hid_only = true;
    bool proportional_smooth = true;
    bool strict_all = false;
    std::uint32_t max_step_x = 24u;
    std::uint32_t max_step_y = 24u;
    std::uint32_t mouse_ttl_ms = 250u;
    std::uint32_t key_ttl_ms = 500u;
    std::uint32_t max_append_per_call = 4u;
};

struct ScreenSettings {
    bool enabled = true;
    bool lock_affinity = true;
    bool deny_tamper = true;
    bool allow_owner = false;
    std::uint32_t mpo_mode = kMpoWin32Wda;
};

struct ProtectSettings {
    bool enabled = true;
    bool hook_open_process = true;
    bool hook_mm_copy_virtual_memory = true;
    bool hook_nt_read_virtual_memory = true;
    bool hook_nt_query_system_information = true;
    bool block_open = true;
    bool deny_all_open = false;
    bool block_read = true;
    bool block_write = false;
    bool hide_query = true;
    bool xo_main_module = true;
    bool hide_kernel_query = false;
    std::uint32_t max_xo_pages = kProtectDefaultMaxXoPages;
};

struct Settings {
    HidSettings hid;
    ScreenSettings screen;
    ProtectSettings protect;
};

inline Settings BuildRuntimeSettings(bool hid_enabled,
                                     bool screen_enabled) noexcept {
    Settings settings{};
    settings.hid.enabled = hid_enabled;
    settings.screen.enabled = screen_enabled;
    settings.protect.enabled = true;
    return settings;
}

inline bool operator==(const HidSettings& a, const HidSettings& b) {
    return a.enabled == b.enabled && a.mouse == b.mouse &&
           a.keyboard == b.keyboard && a.hid_only == b.hid_only &&
           a.proportional_smooth == b.proportional_smooth &&
           a.strict_all == b.strict_all && a.max_step_x == b.max_step_x &&
           a.max_step_y == b.max_step_y &&
           a.mouse_ttl_ms == b.mouse_ttl_ms &&
           a.key_ttl_ms == b.key_ttl_ms &&
           a.max_append_per_call == b.max_append_per_call;
}

inline bool operator!=(const HidSettings& a, const HidSettings& b) {
    return !(a == b);
}

inline bool operator==(const ScreenSettings& a, const ScreenSettings& b) {
    return a.enabled == b.enabled && a.lock_affinity == b.lock_affinity &&
           a.deny_tamper == b.deny_tamper && a.allow_owner == b.allow_owner &&
           a.mpo_mode == b.mpo_mode;
}

inline bool operator!=(const ScreenSettings& a, const ScreenSettings& b) {
    return !(a == b);
}

inline bool operator==(const ProtectSettings& a, const ProtectSettings& b) {
    return a.enabled == b.enabled &&
           a.hook_open_process == b.hook_open_process &&
           a.hook_mm_copy_virtual_memory == b.hook_mm_copy_virtual_memory &&
           a.hook_nt_read_virtual_memory == b.hook_nt_read_virtual_memory &&
           a.hook_nt_query_system_information ==
               b.hook_nt_query_system_information &&
           a.block_open == b.block_open &&
           a.deny_all_open == b.deny_all_open &&
           a.block_read == b.block_read && a.block_write == b.block_write &&
           a.hide_query == b.hide_query &&
           a.xo_main_module == b.xo_main_module &&
           a.hide_kernel_query == b.hide_kernel_query &&
           a.max_xo_pages == b.max_xo_pages;
}

inline bool operator!=(const ProtectSettings& a, const ProtectSettings& b) {
    return !(a == b);
}

inline bool operator==(const Settings& a, const Settings& b) {
    return a.hid == b.hid && a.screen == b.screen &&
           a.protect == b.protect;
}

inline bool operator!=(const Settings& a, const Settings& b) {
    return !(a == b);
}

inline void NormalizeSettings(Settings* settings) {
    if (!settings) return;
    HidSettings& hid = settings->hid;
    if (!hid.mouse && !hid.keyboard) hid.mouse = true;
    if (hid.max_step_x < 1u) hid.max_step_x = 1u;
    if (hid.max_step_y < 1u) hid.max_step_y = 1u;
    if (hid.max_step_x > 128u) hid.max_step_x = 128u;
    if (hid.max_step_y > 128u) hid.max_step_y = 128u;
    if (hid.mouse_ttl_ms < 20u) hid.mouse_ttl_ms = 20u;
    if (hid.mouse_ttl_ms > 5000u) hid.mouse_ttl_ms = 5000u;
    if (hid.key_ttl_ms < 20u) hid.key_ttl_ms = 20u;
    if (hid.key_ttl_ms > 5000u) hid.key_ttl_ms = 5000u;
    if (hid.max_append_per_call < 1u) hid.max_append_per_call = 1u;
    if (hid.max_append_per_call > 8u) hid.max_append_per_call = 8u;

    if (settings->screen.mpo_mode > kMpoMaxMode) {
        settings->screen.mpo_mode = kMpoWin32Wda;
    }

    if (settings->protect.max_xo_pages < 32u) {
        settings->protect.max_xo_pages = 32u;
    }
    if (settings->protect.max_xo_pages > kProtectMaxXoPages) {
        settings->protect.max_xo_pages = kProtectMaxXoPages;
    }
}

inline std::uint32_t BuildInputFlags(const HidSettings& settings) {
    std::uint32_t flags = 0u;
    if (settings.hid_only) flags |= kInputCfgHidOnly;
    if (settings.mouse) {
        flags |= kInputCfgEnableMouse | kInputCfgListenMouseButton;
    }
    if (settings.keyboard) {
        flags |= kInputCfgEnableKeyboard | kInputCfgListenKeyboard;
    }
    if (settings.proportional_smooth) flags |= kInputCfgProportionalSmooth;
    if (settings.strict_all) flags |= kInputCfgStrictAll;
    return flags;
}

// Builds the ATK input configuration that is actually sent to the driver.
// When the shared-view EventHub is available, hotkey listening is independent
// of HID injection: both HID listen hooks stay armed even if injection is
// toggled off. In listen-only mode all class-driver callers are watched so
// non-HID keyboard stacks (PS/2, I2C) keep working.
inline HidSettings BuildInputPlan(const HidSettings& desired,
                                  bool listen_required) {
    if (!listen_required) return desired;
    HidSettings plan = desired;
    if (!desired.enabled) {
        plan = HidSettings{};
        plan.enabled = true;
        plan.hid_only = false;
        plan.proportional_smooth = false;
    }
    plan.mouse = true;
    plan.keyboard = true;
    plan.strict_all = false;
    return plan;
}

inline bool InputPlanHooksReady(const HidSettings& plan,
                                bool mouse_hook_active,
                                bool keyboard_hook_active) {
    if (!plan.mouse && !plan.keyboard) return false;
    if (plan.mouse && !mouse_hook_active) return false;
    if (plan.keyboard && !keyboard_hook_active) return false;
    return true;
}

inline std::uint32_t BuildScreenFlags(const ScreenSettings& settings) {
    std::uint32_t flags = 0u;
    if (settings.lock_affinity) flags |= kScreenFlagLockAffinity;
    if (settings.deny_tamper) flags |= kScreenFlagDenyTamper;
    if (settings.allow_owner) flags |= kScreenFlagAllowOwner;
    return flags & kScreenFlagKnownMask;
}

inline std::uint32_t BuildProtectHookMask(const ProtectSettings& settings) {
    std::uint32_t mask = 0u;
    if (settings.hook_open_process) mask |= kProtectHookNtOpenProcess;
    if (settings.hook_mm_copy_virtual_memory) {
        mask |= kProtectHookMmCopyVirtualMemory;
    }
    if (settings.hook_nt_read_virtual_memory) {
        mask |= kProtectHookNtReadVirtualMemory;
    }
    if (settings.hook_nt_query_system_information) {
        mask |= kProtectHookNtQuerySystemInformation;
    }
    return mask & kProtectHookAll;
}

inline std::uint32_t BuildProtectFlags(const ProtectSettings& settings) {
    std::uint32_t flags = 0u;
    if (settings.block_open) flags |= kProtectFlagBlockOpen;
    if (settings.deny_all_open) flags |= kProtectFlagDenyAllOpen;
    if (settings.block_read) flags |= kProtectFlagBlockRead;
    if (settings.block_write) flags |= kProtectFlagBlockWrite;
    if (settings.hide_query) flags |= kProtectFlagHideQuery;
    if (settings.xo_main_module) flags |= kProtectFlagXoMainModule;
    if (settings.hide_kernel_query) flags |= kProtectFlagHideKernelQuery;
    return flags & kProtectFlagKnownMask;
}

}  // namespace atk_features
