#pragma once

#include "ble_keyboard.h"

enum class BleKeyAction {
    None,
    Character,
    Backspace,
    Enter,
    Left,
    Right,
    Delete,
    LockChanged
};

struct BleKeyState {
    bool caps_lock = false;
    bool num_lock = true;

    uint8_t leds() const
    {
        return (caps_lock ? KB_LED_CAPS_LOCK : 0) |
               (num_lock ? KB_LED_NUM_LOCK : 0);
    }
};

struct BleKeyTranslation {
    BleKeyAction action;
    char character;
};

inline BleKeyTranslation translate_ble_key(const kb_event_t &event, BleKeyState &state)
{
    if (!event.pressed) {
        return {BleKeyAction::None, 0};
    }
    if (event.modifier & (KB_MOD_LCTRL | KB_MOD_RCTRL | KB_MOD_LALT |
                          KB_MOD_RALT | KB_MOD_LGUI | KB_MOD_RGUI)) {
        return {BleKeyAction::None, 0};
    }

    const bool shift = (event.modifier & (KB_MOD_LSHIFT | KB_MOD_RSHIFT)) != 0;
    if (event.keycode == 0x39) {
        state.caps_lock = !state.caps_lock;
        return {BleKeyAction::LockChanged, 0};
    }
    if (event.keycode == 0x53) {
        state.num_lock = !state.num_lock;
        return {BleKeyAction::LockChanged, 0};
    }
    if (event.keycode >= 0x04 && event.keycode <= 0x1d) {
        char letter = static_cast<char>('a' + event.keycode - 0x04);
        if (shift != state.caps_lock) {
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

    if (event.keycode >= 0x59 && event.keycode <= 0x63) {
        if (state.num_lock != shift) {
            constexpr char keypad[] = "1234567890.";
            return {BleKeyAction::Character, keypad[event.keycode - 0x59]};
        }
        switch (event.keycode) {
        case 0x5c: return {BleKeyAction::Left, 0};
        case 0x5e: return {BleKeyAction::Right, 0};
        case 0x63: return {BleKeyAction::Delete, 0};
        default: return {BleKeyAction::None, 0};
        }
    }

    switch (event.keycode) {
    case 0x54: return {BleKeyAction::Character, '/'};
    case 0x55: return {BleKeyAction::Character, '*'};
    case 0x56: return {BleKeyAction::Character, '-'};
    case 0x57: return {BleKeyAction::Character, '+'};
    case KB_KEY_SPACE: return {BleKeyAction::Character, ' '};
    case KB_KEY_BACKSPACE: return {BleKeyAction::Backspace, 0};
    case KB_KEY_DELETE: return {BleKeyAction::Delete, 0};
    case KB_KEY_ENTER:
    case KB_KEY_KP_ENTER: return {BleKeyAction::Enter, 0};
    case KB_KEY_LEFT: return {BleKeyAction::Left, 0};
    case KB_KEY_RIGHT: return {BleKeyAction::Right, 0};
    default: return {BleKeyAction::None, 0};
    }
}
