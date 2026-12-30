#include "../Platform/Atk/AtkEventBusWire.h"

#include <cstddef>
#include <cstdlib>
#include <iostream>

namespace {

void Require(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}

std::uint32_t FakeScan(std::uint32_t virtual_key) {
    switch (virtual_key) {
        case 0x41u: return 0x001Eu;
        case 0x23u: return 0x004Fu;
        case 0x24u: return 0x0047u;
        case 0x25u: return 0x004Bu;
        case 0x26u: return 0x0048u;
        case 0x27u: return 0x004Du;
        case 0x28u: return 0x0050u;
        case 0x21u: return 0x0049u;
        case 0x22u: return 0x0051u;
        case 0x2Du: return 0x0052u;
        case 0x2Eu: return 0x0053u;
        case 0xA0u: return 0x002Au;
        case 0xA1u: return 0x0036u;
        case 0xA2u: return 0x001Du;
        case 0xA3u: return 0xE01Du;
        case 0xA4u: return 0x0038u;
        case 0xA5u: return 0xE038u;
        default: return 0u;
    }
}

}  // namespace

int main() {
    using namespace atk_event_bus;

    Require(kCapabilityInputListen == (1u << 19u),
            "INPUT_LISTEN capability bit matches ATK");
    Require(kCapabilityEventBus == (1u << 20u),
            "EVENT_BUS capability bit matches ATK");
    Require(kInputCfgFlagListenKeyboard == (1u << 5u) &&
                kInputCfgFlagListenMouseButton == (1u << 6u),
            "HID listen config bits match ATK");
    Require(kInputWatchKeyMask == 1u && kInputWatchMouseMask == 2u &&
                kInputWatchDownOnly == 4u,
            "event-bus input watch bits match ATK");

    Require(kKeyFlagE0 == 0x02u && kKeyFlagE1 == 0x04u,
            "ATK key prefix flags match KEYBOARD_INPUT_DATA");
    Require(KeyIndex(0x1Eu, 0u) == 0x01Eu,
            "normal key index is its make code");
    Require(KeyIndex(0x1Du, kKeyFlagE0) == 0x11Du,
            "E0 key index occupies the second bitmap page");
    Require(KeyIndex(0x1Du, kKeyFlagE1) == 0x21Du,
            "E1 key index occupies the third bitmap page");

    InputListenState state{};
    Require(!HasKey(state, 0x1Eu, 0u),
            "empty listener state reports key up");
    state.key_bitmap[0] = 1ULL << 0x1Eu;
    Require(HasKey(state, 0x1Eu, 0u),
            "normal key lookup reads KeyBitmap");
    const std::uint32_t e0_index = KeyIndex(0x1Du, kKeyFlagE0);
    state.key_bitmap[e0_index >> 6u] |= 1ULL << (e0_index & 63u);
    Require(HasKey(state, 0x1Du, kKeyFlagE0),
            "E0 key lookup uses prefix-qualified index");
    Require(!HasKey(state, 0x1Du, kKeyFlagMake),
            "E0 key does not alias its non-prefixed scan code");

    std::uint64_t watch[16]{};
    SetWatchKey(watch, 0x1Du, kKeyFlagE0);
    Require((watch[e0_index >> 6u] &
             (1ULL << (e0_index & 63u))) != 0ULL,
            "watch mask uses prefix-qualified key index");

    VirtualKeyBinding left =
        ResolveVirtualKey(0x01u, &FakeScan);
    state = InputListenState{};
    state.mouse_buttons = kMouseStateLeft;
    Require(left.mouse_button_mask == kMouseStateLeft &&
                IsPressed(state, left),
            "VK_LBUTTON maps to ATK live mouse state");
    state.mouse_buttons = kMouseStateRight;
    Require(!IsPressed(state, left),
            "mouse state lookup does not alias another button");

    VirtualKeyBinding key_a = ResolveVirtualKey(0x41u, &FakeScan);
    Require(key_a.key_count == 1u &&
                key_a.keys[0].make_code == 0x1Eu &&
                key_a.keys[0].key_flags == 0u,
            "normal virtual key maps to make code");
    VirtualKeyBinding rctrl = ResolveVirtualKey(0xA3u, &FakeScan);
    Require(rctrl.key_count == 1u &&
                rctrl.keys[0].make_code == 0x1Du &&
                rctrl.keys[0].key_flags == kKeyFlagE0,
            "extended scan code sets ATK E0 flag");
    VirtualKeyBinding shift = ResolveVirtualKey(0x10u, &FakeScan);
    Require(shift.key_count == 2u &&
                shift.keys[0].make_code == 0x2Au &&
                shift.keys[1].make_code == 0x36u,
            "generic VK_SHIFT covers both physical shifts");
    state = InputListenState{};
    const std::uint32_t rshift_index = KeyIndex(0x36u, 0u);
    state.key_bitmap[rshift_index >> 6u] |=
        1ULL << (rshift_index & 63u);
    Require(IsPressed(state, shift),
            "generic shift lookup accepts the right-shift make code");

    VirtualKeyBinding ctrl = ResolveVirtualKey(0x11u, &FakeScan);
    Require(ctrl.key_count == 2u &&
                (ctrl.keys[1].key_flags & kKeyFlagE0) != 0u,
            "generic VK_CONTROL includes right-control E0");
    VirtualKeyBinding alt = ResolveVirtualKey(0x12u, &FakeScan);
    Require(alt.key_count == 2u &&
                (alt.keys[1].key_flags & kKeyFlagE0) != 0u,
            "generic VK_MENU includes right-alt E0");

    const VirtualKeyBinding home = ResolveVirtualKey(0x24u, &FakeScan);
    Require(home.key_count == 1u &&
                home.keys[0].make_code == 0x47u &&
                home.keys[0].key_flags == kKeyFlagE0,
            "VK_HOME gets the physical E0 prefix missing from MAPVK_VK_TO_VSC_EX");
    const VirtualKeyBinding end = ResolveVirtualKey(0x23u, &FakeScan);
    Require(end.key_count == 1u &&
                end.keys[0].make_code == 0x4Fu &&
                end.keys[0].key_flags == kKeyFlagE0,
            "VK_END gets the physical E0 prefix");
    state = InputListenState{};
    const std::uint32_t home_index = KeyIndex(0x47u, kKeyFlagE0);
    state.key_bitmap[home_index >> 6u] |=
        1ULL << (home_index & 63u);
    Require(IsPressed(state, home),
            "E0 Home state satisfies the VK_HOME hotkey lookup");
    Require(!HasKey(state, 0x47u, kKeyFlagMake),
            "Home lookup does not fall back to the keypad-7 scan code");

    const struct {
        std::uint32_t virtual_key;
        std::uint16_t make_code;
    } extended_navigation[] = {
        {0x21u, 0x49u}, {0x22u, 0x51u}, {0x25u, 0x4Bu},
        {0x26u, 0x48u}, {0x27u, 0x4Du}, {0x28u, 0x50u},
        {0x2Du, 0x52u}, {0x2Eu, 0x53u},
    };
    for (const auto& item : extended_navigation) {
        const VirtualKeyBinding binding =
            ResolveVirtualKey(item.virtual_key, &FakeScan);
        Require(binding.key_count == 1u &&
                    binding.keys[0].make_code == item.make_code &&
                    binding.keys[0].key_flags == kKeyFlagE0,
                "extended navigation keys carry the E0 prefix");
    }

    Require(sizeof(InputListenState) == 152u &&
                offsetof(InputListenState, key_bitmap) == 24u,
            "ATK_INPUT_LISTEN_STATE layout matches the DLL");
    Require(sizeof(EventBusRecord) == 56u &&
                offsetof(EventBusRecord, channel) == 16u &&
                offsetof(EventBusRecord, payload) == 24u,
            "ATK_EVBUS_RECORD layout matches the DLL");
    Require(sizeof(EventBusCapturePayload) == 32u &&
                sizeof(EventBusProbePayload) == 32u &&
                sizeof(EventBusInputWatch) == 144u,
            "EventHub payload and watch ABI sizes match the DLL");

    std::cout << "ATK event-bus wire and HID mapping tests passed.\n";
    return 0;
}
