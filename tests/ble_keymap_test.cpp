#include <cassert>

#include "ble_keymap.h"
#include "ble_layout.h"

namespace {
kb_event_t key(uint8_t code, uint8_t modifier = 0, bool pressed = true)
{
    return {modifier, code, 0, pressed};
}

void character(BleKeyState &state, uint8_t code, uint32_t expected, uint8_t modifier = 0)
{
    const auto translated = translate_ble_key(key(code, modifier), state);
    assert(translated.action == BleKeyAction::Character && translated.character == expected);
}
}

int main()
{
    assert(ble_layout_from_country(9) == BleLayout::German);
    assert(ble_layout_from_country(33) == BleLayout::Us);
    assert(ble_layout_from_country(0) == BleLayout::Unknown);
    assert(ble_layout_from_country(32) == BleLayout::Unknown);
    assert(ble_layout_from_saved(1) == BleLayout::Us);
    assert(ble_layout_from_saved(2) == BleLayout::German);
    assert(ble_layout_from_saved(255) == BleLayout::Unknown);
    BleKeyState state;
    assert(state.leds() == KB_LED_NUM_LOCK);
    character(state, 0x04, 'a');
    character(state, 0x04, 'A', KB_MOD_RSHIFT);
    character(state, 0x1e, '1');
    character(state, 0x1e, '!', KB_MOD_LSHIFT);
    character(state, 0x32, '#');
    character(state, 0x32, '~', KB_MOD_LSHIFT);
    character(state, KB_KEY_SPACE, ' ');

    assert(translate_ble_key(key(0x39), state).action == BleKeyAction::LockChanged);
    assert(state.leds() == (KB_LED_CAPS_LOCK | KB_LED_NUM_LOCK));
    character(state, 0x04, 'A');
    character(state, 0x04, 'a', KB_MOD_LSHIFT);
    character(state, 0x1e, '1');
    assert(translate_ble_key(key(0x39, 0, false), state).action == BleKeyAction::None);
    character(state, 0x04, 'A');
    assert(translate_ble_key(key(0x39), state).action == BleKeyAction::LockChanged);
    character(state, 0x04, 'a');

    constexpr char digits[] = "1234567890.";
    for (unsigned i = 0; i < sizeof(digits) - 1; ++i) {
        character(state, static_cast<uint8_t>(0x59 + i), digits[i]);
    }
    character(state, 0x54, '/');
    character(state, 0x55, '*');
    character(state, 0x56, '-');
    character(state, 0x57, '+');
    assert(translate_ble_key(key(0x5c, KB_MOD_LSHIFT), state).action == BleKeyAction::Left);
    assert(translate_ble_key(key(0x53), state).action == BleKeyAction::LockChanged);
    assert(state.leds() == 0);
    assert(translate_ble_key(key(0x5c), state).action == BleKeyAction::Left);
    assert(translate_ble_key(key(0x5e), state).action == BleKeyAction::Right);
    assert(translate_ble_key(key(0x63), state).action == BleKeyAction::Delete);
    assert(translate_ble_key(key(0x59), state).action == BleKeyAction::None);
    character(state, 0x59, '1', KB_MOD_RSHIFT);
    character(state, 0x54, '/');
    assert(translate_ble_key(key(0x53, 0, false), state).action == BleKeyAction::None);
    assert(state.leds() == 0);
    assert(translate_ble_key(key(0x53), state).action == BleKeyAction::LockChanged);
    character(state, 0x59, '1');

    assert(translate_ble_key(key(KB_KEY_BACKSPACE), state).action == BleKeyAction::Backspace);
    assert(translate_ble_key(key(KB_KEY_DELETE), state).action == BleKeyAction::Delete);
    assert(translate_ble_key(key(KB_KEY_ENTER), state).action == BleKeyAction::Enter);
    assert(translate_ble_key(key(KB_KEY_KP_ENTER), state).action == BleKeyAction::Enter);
    assert(translate_ble_key(key(KB_KEY_LEFT), state).action == BleKeyAction::Left);
    assert(translate_ble_key(key(KB_KEY_RIGHT), state).action == BleKeyAction::Right);
    assert(translate_ble_key(key(0x04, 0, false), state).action == BleKeyAction::None);
    assert(translate_ble_key(key(0x04, KB_MOD_LCTRL), state).action == BleKeyAction::None);
    assert(translate_ble_key(key(0x04, KB_MOD_RALT), state).action == BleKeyAction::None);

    state.german = true;
    character(state, 0x1c, 'z');
    character(state, 0x1d, 'y');
    character(state, 0x1f, '"', KB_MOD_LSHIFT);
    character(state, 0x20, 0x00a7, KB_MOD_LSHIFT);
    character(state, 0x2f, 0x00fc);
    character(state, 0x33, 0x00f6);
    character(state, 0x34, 0x00e4);
    character(state, 0x2d, 0x00df);
    character(state, 0x64, '<');
    character(state, 0x64, '|', KB_MOD_RALT);
    character(state, 0x14, '@', KB_MOD_RALT);
    character(state, 0x08, 0x20ac, KB_MOD_RALT);
    character(state, 0x1f, 0x00b2, KB_MOD_RALT);
    character(state, 0x20, 0x00b3, KB_MOD_RALT);
    character(state, 0x24, '{', KB_MOD_RALT);
    character(state, 0x2d, '\\', KB_MOD_RALT);
    character(state, 0x63, ',');
    assert(translate_ble_key(key(0x39), state).action == BleKeyAction::LockChanged);
    character(state, 0x2f, 0x00dc);
    character(state, 0x2f, 0x00fc, KB_MOD_LSHIFT);
    assert(translate_ble_key(key(0x2e), state).action == BleKeyAction::None);
    character(state, 0x08, 0x00c9);
    assert(translate_ble_key(key(0x2e, KB_MOD_LSHIFT), state).action == BleKeyAction::None);
    character(state, KB_KEY_SPACE, '`');
    assert(translate_ble_key(key(0x35), state).action == BleKeyAction::None);
    auto pair = translate_ble_key(key(0x05), state);
    assert(pair.action == BleKeyAction::Character && pair.character == '^' && pair.second == 'B');
    assert(translate_ble_key(key(0x35), state).action == BleKeyAction::None);
    assert(translate_ble_key(key(KB_KEY_BACKSPACE), state).action == BleKeyAction::None);
    character(state, 0x04, 'A');
    assert(translate_ble_key(key(0x35), state).action == BleKeyAction::None);
    assert(translate_ble_key(key(KB_KEY_ENTER), state).action == BleKeyAction::Enter);
    character(state, 0x04, 'A');
    return 0;
}
