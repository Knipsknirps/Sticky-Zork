#include <cassert>

#include "ble_keymap.h"

namespace {
kb_event_t key(uint8_t code, uint8_t modifier = 0, bool pressed = true)
{
    return {modifier, code, 0, pressed};
}

void character(BleKeyState &state, uint8_t code, char expected, uint8_t modifier = 0)
{
    const auto translated = translate_ble_key(key(code, modifier), state);
    assert(translated.action == BleKeyAction::Character && translated.character == expected);
}
}

int main()
{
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
    return 0;
}
