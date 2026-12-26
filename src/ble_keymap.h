#pragma once

#include "ble_keyboard.h"

enum class BleKeyAction {
    None,
    Character,
    Backspace,
    Enter,
    Left,
    Right
};

struct BleKeyTranslation {
    BleKeyAction action;
    char character;
};

inline BleKeyTranslation translate_ble_key(const kb_event_t &event)
{
    if (!event.pressed) {
        return {BleKeyAction::None, 0};
    }
    if (event.modifier & (KB_MOD_LCTRL | KB_MOD_RCTRL | KB_MOD_LALT |
                          KB_MOD_RALT | KB_MOD_LGUI | KB_MOD_RGUI)) {
        return {BleKeyAction::None, 0};
    }

    const bool shift = (event.modifier & (KB_MOD_LSHIFT | KB_MOD_RSHIFT)) != 0;
    if (event.keycode >= 0x04 && event.keycode <= 0x1d) {
        char letter = static_cast<char>('a' + event.keycode - 0x04);
        if (shift) {
            letter = static_cast<char>(letter - 'a' + 'A');
        }
        return {BleKeyAction::Character, letter};
    }

    if (event.keycode >= 0x1e && event.keycode <= 0x27) {
        constexpr char plain[] = "1234567890";
        constexpr char shifted[] = "!@#$%^&*()";
        const unsigned index = event.keycode - 0x1e;
        return {BleKeyAction::Character, shift ? shifted[index] : plain[index]};
    }

    if (event.keycode >= 0x2d && event.keycode <= 0x38) {
        constexpr char plain[] = R"(-=[]\#;'`,./)";
        constexpr char shifted[] = R"(_+{}|~:"~<>?)";
        const unsigned index = event.keycode - 0x2d;
        return {BleKeyAction::Character, shift ? shifted[index] : plain[index]};
    }

    switch (event.keycode) {
    case KB_KEY_SPACE: return {BleKeyAction::Character, ' '};
    case KB_KEY_BACKSPACE: return {BleKeyAction::Backspace, 0};
    case KB_KEY_ENTER:
    case KB_KEY_KP_ENTER: return {BleKeyAction::Enter, 0};
    case KB_KEY_LEFT: return {BleKeyAction::Left, 0};
    case KB_KEY_RIGHT: return {BleKeyAction::Right, 0};
    default: return {BleKeyAction::None, 0};
    }
}
