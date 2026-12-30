#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace atk_event_bus {

using AtkEventHub = void*;

inline constexpr std::uint32_t kCapabilityInputListen = 1u << 19;
inline constexpr std::uint32_t kCapabilityEventBus = 1u << 20;

inline constexpr std::uint32_t kInputCfgFlagListenKeyboard = 1u << 5;
inline constexpr std::uint32_t kInputCfgFlagListenMouseButton = 1u << 6;
inline constexpr std::uint32_t kInputCfgFlagListenMouseMove = 1u << 7;
inline constexpr std::uint32_t kInputCfgFlagListenNoRepeat = 1u << 8;
inline constexpr std::uint32_t kInputCfgFlagListenCoalesceMove = 1u << 9;

inline constexpr std::uint32_t kMouseStateLeft = 1u << 0;
inline constexpr std::uint32_t kMouseStateRight = 1u << 1;
inline constexpr std::uint32_t kMouseStateMiddle = 1u << 2;
inline constexpr std::uint32_t kMouseStateX1 = 1u << 3;
inline constexpr std::uint32_t kMouseStateX2 = 1u << 4;
inline constexpr std::uint32_t kMouseStateAll = 0x1Fu;

inline constexpr std::uint16_t kKeyFlagMake = 0x0000u;
inline constexpr std::uint16_t kKeyFlagBreak = 0x0001u;
inline constexpr std::uint16_t kKeyFlagE0 = 0x0002u;
inline constexpr std::uint16_t kKeyFlagE1 = 0x0004u;

inline constexpr std::uint16_t kEventChannelNone = 0u;
inline constexpr std::uint16_t kEventChannelInput = 1u;
inline constexpr std::uint16_t kEventChannelCapture = 2u;
inline constexpr std::uint16_t kEventChannelProbe = 3u;
inline constexpr std::uint16_t kEventChannelScreenGuard = 4u;
inline constexpr std::uint16_t kEventChannelProtect = 5u;
inline constexpr std::uint16_t kEventChannelMailbox = 6u;

inline constexpr std::uint32_t kEventMaskInput = 1u << 0;
inline constexpr std::uint32_t kEventMaskCapture = 1u << 1;
inline constexpr std::uint32_t kEventMaskProbe = 1u << 2;
inline constexpr std::uint32_t kEventMaskScreenGuard = 1u << 3;
inline constexpr std::uint32_t kEventMaskProtect = 1u << 4;
inline constexpr std::uint32_t kEventMaskMailbox = 1u << 5;

inline constexpr std::uint32_t kEventRingFast = 1u << 0;
inline constexpr std::uint32_t kEventRingRoot = 1u << 1;

inline constexpr std::uint32_t kInputWatchKeyMask = 1u << 0;
inline constexpr std::uint32_t kInputWatchMouseMask = 1u << 1;
inline constexpr std::uint32_t kInputWatchDownOnly = 1u << 2;
inline constexpr std::uint32_t kInputWatchKnownFlags = 0x07u;

inline constexpr std::uint32_t kHubFlagManualPump = 1u << 0;
inline constexpr std::uint32_t kEventBusMaxPayloadBytes = 32u;

struct InputListenState {
    std::uint32_t mouse_buttons;
    std::uint32_t reserved;
    std::uint64_t last_seq;
    std::uint64_t dropped_events;
    std::uint64_t key_bitmap[16];
};
static_assert(sizeof(InputListenState) == 152u,
              "ATK_INPUT_LISTEN_STATE ABI mismatch");

struct EventBusRecord {
    std::uint64_t seq;
    std::uint64_t timestamp_tsc;
    std::uint16_t channel;
    std::uint16_t subtype;
    std::uint16_t flags;
    std::uint16_t payload_bytes;
    std::uint8_t payload[kEventBusMaxPayloadBytes];
};
static_assert(sizeof(EventBusRecord) == 56u, "ATK_EVBUS_RECORD ABI mismatch");

struct EventBusInputPayload {
    std::uint32_t kind;
    std::uint16_t unit_id;
    std::uint16_t flags;
    std::uint16_t make_code;
    std::uint16_t button_flags;
    std::int16_t button_data;
    std::uint16_t reserved;
    std::int32_t delta_x;
    std::int32_t delta_y;
};
static_assert(sizeof(EventBusInputPayload) <= kEventBusMaxPayloadBytes,
              "ATK_EVBUS_INPUT_PAYLOAD is too large");

struct EventBusCapturePayload {
    std::uint64_t event_seq;
    std::uint64_t capture_id;
    std::uint32_t process_id;
    std::uint32_t thread_id;
    std::uint32_t record_bytes;
    std::uint32_t flags;
};
static_assert(sizeof(EventBusCapturePayload) == 32u,
              "ATK_EVBUS_CAPTURE_PAYLOAD ABI mismatch");

struct EventBusProbePayload {
    std::uint64_t hook_id;
    std::uint64_t target_address;
    std::uint32_t process_id;
    std::uint32_t thread_id;
    std::uint32_t reg_mask;
    std::uint32_t reserved;
};
static_assert(sizeof(EventBusProbePayload) == 32u,
              "ATK_EVBUS_PROBE_PAYLOAD ABI mismatch");

struct EventBusInputWatch {
    std::uint32_t struct_size;
    std::uint32_t watch_flags;
    std::uint32_t notify_mouse_mask;
    std::uint32_t reserved;
    std::uint64_t notify_key_mask[16];
};
static_assert(sizeof(EventBusInputWatch) == 144u,
              "ATK_EVBUS_INPUT_WATCH ABI mismatch");

using EventCallback = void(__stdcall*)(
    const EventBusRecord* record,
    void* user_context);
using DroppedCallback = void(__stdcall*)(
    std::uint32_t ring_bit,
    std::uint64_t dropped_count,
    void* user_context);

inline constexpr std::uint32_t KeyIndex(
    std::uint16_t make_code,
    std::uint16_t key_flags) noexcept {
    return ((static_cast<std::uint32_t>(
                 key_flags & (kKeyFlagE0 | kKeyFlagE1))
             << 7u) |
            static_cast<std::uint32_t>(make_code & 0xFFu));
}

inline void SetWatchKey(
    std::uint64_t key_mask[16],
    std::uint16_t make_code,
    std::uint16_t key_flags) noexcept {
    if (!key_mask) {
        return;
    }
    const std::uint32_t index = KeyIndex(make_code, key_flags);
    key_mask[index >> 6u] |= (1ULL << (index & 63u));
}

inline bool HasKey(
    const InputListenState& state,
    std::uint16_t make_code,
    std::uint16_t key_flags) noexcept {
    const std::uint32_t index = KeyIndex(make_code, key_flags);
    return (state.key_bitmap[index >> 6u] &
            (1ULL << (index & 63u))) != 0ULL;
}

struct KeyStroke {
    std::uint16_t make_code = 0u;
    std::uint16_t key_flags = 0u;
};

struct VirtualKeyBinding {
    std::uint32_t mouse_button_mask = 0u;
    std::uint8_t key_count = 0u;
    std::array<KeyStroke, 2> keys{};
};

inline void AddScanCode(
    VirtualKeyBinding* binding,
    std::uint32_t scan_code_ext,
    bool force_extended = false) noexcept {
    if (!binding || scan_code_ext == 0u ||
        binding->key_count >= binding->keys.size()) {
        return;
    }
    KeyStroke stroke{};
    stroke.make_code =
        static_cast<std::uint16_t>(scan_code_ext & 0xFFu);
    const std::uint32_t prefix = scan_code_ext & 0xFF00u;
    if (prefix == 0xE100u) {
        stroke.key_flags |= kKeyFlagE1;
    } else if (prefix == 0xE000u ||
               (prefix == 0u && force_extended)) {
        stroke.key_flags |= kKeyFlagE0;
    }
    if (stroke.make_code != 0u) {
        binding->keys[binding->key_count++] = stroke;
    }
}

inline bool UsesExtendedScanPrefix(std::uint32_t virtual_key) noexcept {
    switch (virtual_key) {
        case 0x03u:  // VK_CANCEL
        case 0x21u:  // VK_PRIOR
        case 0x22u:  // VK_NEXT
        case 0x23u:  // VK_END
        case 0x24u:  // VK_HOME
        case 0x25u:  // VK_LEFT
        case 0x26u:  // VK_UP
        case 0x27u:  // VK_RIGHT
        case 0x28u:  // VK_DOWN
        case 0x2Du:  // VK_INSERT
        case 0x2Eu:  // VK_DELETE
        case 0x5Bu:  // VK_LWIN
        case 0x5Cu:  // VK_RWIN
        case 0x5Du:  // VK_APPS
        case 0x6Fu:  // VK_DIVIDE
        case 0xA3u:  // VK_RCONTROL
        case 0xA5u:  // VK_RMENU
            return true;
        default:
            return false;
    }
}

// Converts a Windows virtual-key code into the physical HID fields tracked by
// ATK. The mapper parameter is injectable so the ABI behavior can be tested
// without relying on the active keyboard layout.
template <typename ScanMapper>
inline VirtualKeyBinding ResolveVirtualKey(
    std::uint32_t virtual_key,
    ScanMapper&& map_virtual_key_to_scan) noexcept {
    VirtualKeyBinding binding{};
    switch (virtual_key) {
        case 0x01u:  // VK_LBUTTON
            binding.mouse_button_mask = kMouseStateLeft;
            return binding;
        case 0x02u:  // VK_RBUTTON
            binding.mouse_button_mask = kMouseStateRight;
            return binding;
        case 0x04u:  // VK_MBUTTON
            binding.mouse_button_mask = kMouseStateMiddle;
            return binding;
        case 0x05u:  // VK_XBUTTON1
            binding.mouse_button_mask = kMouseStateX1;
            return binding;
        case 0x06u:  // VK_XBUTTON2
            binding.mouse_button_mask = kMouseStateX2;
            return binding;
        default:
            break;
    }

    const auto add_mapped = [&](std::uint32_t mapped_virtual_key) {
        AddScanCode(&binding,
                    map_virtual_key_to_scan(mapped_virtual_key),
                    UsesExtendedScanPrefix(mapped_virtual_key));
    };
    if (virtual_key == 0x10u) {  // VK_SHIFT
        add_mapped(0xA0u);
        add_mapped(0xA1u);
        return binding;
    }
    if (virtual_key == 0x11u) {  // VK_CONTROL
        add_mapped(0xA2u);
        add_mapped(0xA3u);
        return binding;
    }
    if (virtual_key == 0x12u) {  // VK_MENU
        add_mapped(0xA4u);
        add_mapped(0xA5u);
        return binding;
    }

    add_mapped(virtual_key);
    return binding;
}

inline bool IsPressed(
    const InputListenState& state,
    const VirtualKeyBinding& binding) noexcept {
    if ((state.mouse_buttons & binding.mouse_button_mask) != 0u) {
        return true;
    }
    for (std::uint8_t index = 0u; index < binding.key_count; ++index) {
        const KeyStroke& stroke = binding.keys[index];
        if (HasKey(state, stroke.make_code, stroke.key_flags)) {
            return true;
        }
    }
    return false;
}

}  // namespace atk_event_bus
