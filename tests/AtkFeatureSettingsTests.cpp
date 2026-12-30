#include "../Platform/Atk/AtkFeatureSettings.h"
#include "../Platform/Atk/AtkFeatureWire.h"

#include <cstdlib>
#include <iostream>

namespace {

void Require(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}

}  // namespace

int main() {
    atk_features::Settings defaults{};
    Require(!defaults.hid.enabled, "HID defaults off");
    Require(defaults.screen.enabled, "Screen Guard defaults on");
    Require(defaults.protect.enabled, "application protection defaults on");
    const atk_features::Settings runtime_defaults =
        atk_features::BuildRuntimeSettings(false, false);
    Require(!runtime_defaults.hid.enabled && !runtime_defaults.screen.enabled &&
                runtime_defaults.protect.enabled,
            "runtime settings keep protection enabled without exposing it");
    const atk_features::Settings runtime_enabled =
        atk_features::BuildRuntimeSettings(true, true);
    Require(runtime_enabled.hid.enabled && runtime_enabled.screen.enabled &&
                runtime_enabled.protect.enabled,
            "runtime settings expose only HID and screen enable bits");
    Require(runtime_enabled.screen.lock_affinity &&
                runtime_enabled.screen.deny_tamper &&
                !runtime_enabled.screen.allow_owner &&
                runtime_enabled.screen.mpo_mode ==
                    atk_features::kMpoWin32Wda,
            "Screen Guard internal options stay fixed at defaults");
    Require(runtime_enabled.protect.hook_open_process &&
                runtime_enabled.protect.hook_mm_copy_virtual_memory &&
                runtime_enabled.protect.hook_nt_read_virtual_memory &&
                runtime_enabled.protect.hook_nt_query_system_information &&
                runtime_enabled.protect.block_open &&
                runtime_enabled.protect.block_read &&
                runtime_enabled.protect.hide_query &&
                runtime_enabled.protect.xo_main_module &&
                !runtime_enabled.protect.block_write &&
                !runtime_enabled.protect.deny_all_open &&
                !runtime_enabled.protect.hide_kernel_query &&
                runtime_enabled.protect.max_xo_pages ==
                    atk_features::kProtectDefaultMaxXoPages,
            "application protection internal policy stays fixed at defaults");
    Require(!defaults.screen.allow_owner,
            "Screen Guard denies owner tampering by default");
    Require(atk_features::BuildInputFlags(defaults.hid) ==
                (atk_features::kInputCfgHidOnly |
                 atk_features::kInputCfgEnableMouse |
                 atk_features::kInputCfgProportionalSmooth |
                 atk_features::kInputCfgListenMouseButton),
            "default HID flags enable mouse mixing, HID-only, smoothing and listening");
    Require(atk_features::BuildInputPlan(defaults.hid, false) == defaults.hid,
            "non-EventHub backends keep the requested HID settings");
    const atk_features::HidSettings listen_only =
        atk_features::BuildInputPlan(defaults.hid, true);
    Require(listen_only.enabled && listen_only.mouse && listen_only.keyboard &&
                !listen_only.hid_only && !listen_only.proportional_smooth &&
                !listen_only.strict_all,
            "listen-only plan arms both hooks and watches all callers");
    Require(atk_features::BuildInputFlags(listen_only) ==
                (atk_features::kInputCfgEnableMouse |
                 atk_features::kInputCfgEnableKeyboard |
                 atk_features::kInputCfgListenKeyboard |
                 atk_features::kInputCfgListenMouseButton),
            "listen-only plan maps to enable+listen bits without HID-only filter");
    atk_features::HidSettings mouse_only{};
    mouse_only.enabled = true;
    mouse_only.mouse = true;
    mouse_only.keyboard = false;
    mouse_only.hid_only = true;
    mouse_only.proportional_smooth = true;
    const atk_features::HidSettings mouse_plan =
        atk_features::BuildInputPlan(mouse_only, true);
    Require(mouse_plan.enabled && mouse_plan.mouse && mouse_plan.keyboard &&
                mouse_plan.hid_only && mouse_plan.proportional_smooth,
            "EventHub plan keeps injection options but always arms both listen hooks");
    Require(atk_features::BuildInputFlags(mouse_plan) ==
                (atk_features::kInputCfgHidOnly |
                 atk_features::kInputCfgEnableMouse |
                 atk_features::kInputCfgEnableKeyboard |
                 atk_features::kInputCfgProportionalSmooth |
                 atk_features::kInputCfgListenKeyboard |
                 atk_features::kInputCfgListenMouseButton),
            "EventHub plan adds keyboard/keyboard-listen bits to mouse-only injection");
    Require(atk_features::InputPlanHooksReady(mouse_only, true, false),
            "non-EventHub mouse-only injection needs only its requested hook");
    Require(!atk_features::InputPlanHooksReady(mouse_plan, true, false),
            "EventHub plan requires the keyboard listener hook even for mouse-only injection");
    Require(!atk_features::InputPlanHooksReady(mouse_plan, false, true),
            "EventHub plan requires the mouse listener hook");
    Require(atk_features::InputPlanHooksReady(mouse_plan, true, true),
            "EventHub plan is ready with both listener hooks active");
    atk_features::HidSettings no_hooks{};
    no_hooks.mouse = false;
    no_hooks.keyboard = false;
    Require(!atk_features::InputPlanHooksReady(no_hooks, true, true),
            "an empty input plan is never considered ready");
    Require(atk_features::BuildScreenFlags(defaults.screen) ==
                (atk_features::kScreenFlagLockAffinity |
                 atk_features::kScreenFlagDenyTamper),
            "default Screen Guard flags lock affinity and deny tampering");
    Require(atk_features::BuildProtectHookMask(defaults.protect) ==
                atk_features::kProtectHookAll,
            "default application protection enables all kernel hooks");
    Require(atk_features::BuildProtectFlags(defaults.protect) ==
                (atk_features::kProtectFlagBlockOpen |
                 atk_features::kProtectFlagBlockRead |
                 atk_features::kProtectFlagHideQuery |
                 atk_features::kProtectFlagXoMainModule),
            "default application protection flags match ATK defaults");

    atk_features::Settings all{};
    all.hid.enabled = true;
    all.hid.mouse = true;
    all.hid.keyboard = true;
    all.hid.hid_only = true;
    all.hid.proportional_smooth = true;
    all.hid.strict_all = true;
    Require(atk_features::BuildInputFlags(all.hid) == 0x7Fu,
            "all HID mixing and listening option bits are mapped");
    Require(atk_features::kInputEvtResetSmooth == 0x01u,
            "RESET_SMOOTH event flag matches ATK_INPUT_EVT_FLAG_RESET_SMOOTH");
    Require(atk_features::kInputTtlInfinite == 0xFFFFFFFFu,
            "infinite TTL matches ATK_INPUT_TTL_INFINITE");
    Require(atk_features::kMouseBtnLeftDown == 0x0001u &&
                atk_features::kMouseBtnLeftUp == 0x0002u,
            "left button flags match ATK mouse button ABI");
    Require(atk_features::kMouseReleaseMask == 0x02AAu &&
                (atk_features::kMouseReleaseMask &
                 atk_features::kMouseBtnLeftDown) == 0u,
            "release mask covers all up flags and excludes left-down");

    all.screen.enabled = true;
    all.screen.lock_affinity = true;
    all.screen.deny_tamper = true;
    all.screen.allow_owner = true;
    Require(atk_features::BuildScreenFlags(all.screen) == 0x07u,
            "all Screen Guard option bits are mapped");

    all.protect.enabled = true;
    all.protect.hook_open_process = true;
    all.protect.hook_mm_copy_virtual_memory = true;
    all.protect.hook_nt_read_virtual_memory = true;
    all.protect.hook_nt_query_system_information = true;
    all.protect.block_open = true;
    all.protect.deny_all_open = true;
    all.protect.block_read = true;
    all.protect.block_write = true;
    all.protect.hide_query = true;
    all.protect.xo_main_module = true;
    all.protect.hide_kernel_query = true;
    Require(atk_features::BuildProtectHookMask(all.protect) == 0x0Fu,
            "all application protection hook bits are mapped");
    Require(atk_features::BuildProtectFlags(all.protect) == 0x7Fu,
            "all application protection flag bits are mapped");

    atk_features::Settings clamped{};
    clamped.hid.mouse = false;
    clamped.hid.keyboard = false;
    clamped.hid.max_step_x = 0u;
    clamped.hid.max_step_y = 999u;
    clamped.hid.mouse_ttl_ms = 1u;
    clamped.hid.key_ttl_ms = 99999u;
    clamped.hid.max_append_per_call = 0u;
    clamped.screen.mpo_mode = 99u;
    clamped.protect.max_xo_pages = 1u;
    atk_features::NormalizeSettings(&clamped);
    Require(clamped.hid.mouse, "HID normalization keeps at least mouse enabled");
    Require(clamped.hid.max_step_x == 1u, "HID step minimum is enforced");
    Require(clamped.hid.max_step_y == 128u, "HID step maximum is enforced");
    Require(clamped.hid.mouse_ttl_ms == 20u, "mouse TTL minimum is enforced");
    Require(clamped.hid.key_ttl_ms == 5000u, "keyboard TTL maximum is enforced");
    Require(clamped.hid.max_append_per_call == 1u,
            "append-per-call minimum is enforced");
    Require(clamped.screen.mpo_mode == atk_features::kMpoWin32Wda,
            "unknown MPO mode falls back to Win32 WDA");
    Require(clamped.protect.max_xo_pages == 32u,
            "XO page minimum is enforced");

    clamped.hid.max_append_per_call = 99u;
    clamped.protect.max_xo_pages = 4096u;
    atk_features::NormalizeSettings(&clamped);
    Require(clamped.hid.max_append_per_call == 8u,
            "append-per-call maximum is enforced");
    Require(clamped.protect.max_xo_pages ==
                atk_features::kProtectMaxXoPages,
            "XO page maximum is enforced");

    atk_features::Settings changed = defaults;
    Require(changed == defaults, "equal settings compare equal");
    changed.screen.allow_owner = true;
    Require(changed != defaults,
            "screen tamper-policy changes invalidate cached settings");

    std::cout << "ATK feature settings tests passed.\n";
    return 0;
}
