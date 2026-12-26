#include <cassert>

#include "ble_keymap.h"

namespace {
kb_event_t key(uint8_t code, uint8_t modifier = 0, bool pressed = true)
{
    return {modifier, code, 0, pressed};
}
}

int main()
{
    auto translated = translate_ble_key(key(0x04));
    assert(translated.action == BleKeyAction::Character && translated.character == 'a');
    translated = translate_ble_key(key(0x04, KB_MOD_RSHIFT));
    assert(translated.action == BleKeyAction::Character && translated.character == 'A');
    translated = translate_ble_key(key(0x1e));
    assert(translated.action == BleKeyAction::Character && translated.character == '1');
    translated = translate_ble_key(key(0x1e, KB_MOD_LSHIFT));
    assert(translated.action == BleKeyAction::Character && translated.character == '!');
    translated = translate_ble_key(key(0x32));
    assert(translated.action == BleKeyAction::Character && translated.character == '#');
    translated = translate_ble_key(key(0x32, KB_MOD_LSHIFT));
    assert(translated.action == BleKeyAction::Character && translated.character == '~');
    translated = translate_ble_key(key(KB_KEY_SPACE));
    assert(translated.action == BleKeyAction::Character && translated.character == ' ');
    assert(translate_ble_key(key(KB_KEY_BACKSPACE)).action == BleKeyAction::Backspace);
    assert(translate_ble_key(key(KB_KEY_ENTER)).action == BleKeyAction::Enter);
    assert(translate_ble_key(key(KB_KEY_LEFT)).action == BleKeyAction::Left);
    assert(translate_ble_key(key(KB_KEY_RIGHT)).action == BleKeyAction::Right);
    assert(translate_ble_key(key(0x04, 0, false)).action == BleKeyAction::None);
    assert(translate_ble_key(key(0x04, KB_MOD_LCTRL)).action == BleKeyAction::None);
    assert(translate_ble_key(key(0x04, KB_MOD_RALT)).action == BleKeyAction::None);
    assert(translate_ble_key(key(0x39)).action == BleKeyAction::None);
    return 0;
}
