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
    LockChanged,
    DeadKey
};

struct BleKeyState {
    bool caps_lock = false;
    bool num_lock = true;
    bool german = false;
    uint32_t dead_key = 0;

    uint8_t leds() const
    {
        return (caps_lock ? KB_LED_CAPS_LOCK : 0) |
               (num_lock ? KB_LED_NUM_LOCK : 0);
    }
};

struct BleKeyTranslation {
    BleKeyAction action;
    uint32_t character;
    uint32_t second = 0;
};

inline BleKeyTranslation translate_ble_key_raw(const kb_event_t &event, BleKeyState &state)
{
    if (!event.pressed) {
        return {BleKeyAction::None, 0};
    }
    if (event.modifier & (KB_MOD_LCTRL | KB_MOD_RCTRL | KB_MOD_LALT |
                          KB_MOD_LGUI | KB_MOD_RGUI)) {
        return {BleKeyAction::None, 0};
    }

    const bool shift = (event.modifier & (KB_MOD_LSHIFT | KB_MOD_RSHIFT)) != 0;
    const bool altgr = (event.modifier & KB_MOD_RALT) != 0;
    if (altgr) {
        if (!state.german) return {BleKeyAction::None, 0};
        switch (event.keycode) {
        case 0x14: return {BleKeyAction::Character, '@'};
        case 0x08: return {BleKeyAction::Character, 0x20ac};
        case 0x10: return {BleKeyAction::Character, 0x00b5};
        case 0x1f: return {BleKeyAction::Character, 0x00b2};
        case 0x20: return {BleKeyAction::Character, 0x00b3};
        case 0x24: return {BleKeyAction::Character, '{'};
        case 0x25: return {BleKeyAction::Character, '['};
        case 0x26: return {BleKeyAction::Character, ']'};
        case 0x27: return {BleKeyAction::Character, '}'};
        case 0x2d: return {BleKeyAction::Character, '\\'};
        case 0x30: return {BleKeyAction::Character, '~'};
        case 0x64: return {BleKeyAction::Character, '|'};
        default: return {BleKeyAction::None, 0};
        }
    }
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
        if (state.german && letter == 'y') letter = 'z';
        else if (state.german && letter == 'z') letter = 'y';
        if (shift != state.caps_lock) {
            letter = static_cast<char>(letter - 'a' + 'A');
        }
        return {BleKeyAction::Character, static_cast<uint32_t>(letter)};
    }

    if (event.keycode >= 0x1e && event.keycode <= 0x27) {
        constexpr char plain[] = "1234567890";
        constexpr char shifted[] = "!@#$%^&*()";
        constexpr uint32_t german_shifted[] = {'!', '"', 0x00a7, '$', '%', '&', '/', '(', ')', '='};
        const unsigned index = event.keycode - 0x1e;
        return {BleKeyAction::Character, shift ? (state.german ? german_shifted[index] :
                                                   static_cast<uint32_t>(shifted[index])) :
                                                static_cast<uint32_t>(plain[index])};
    }

    if (state.german && event.keycode >= 0x2d && event.keycode <= 0x38) {
        constexpr uint32_t plain[] = {0x00df, 0x00b4, 0x00fc, '+', '#', '#',
                                       0x00f6, 0x00e4, '^', ',', '.', '-'};
        constexpr uint32_t shifted[] = {'?', '`', 0x00dc, '*', '\'', '\'',
                                         0x00d6, 0x00c4, 0x00b0, ';', ':', '_'};
        const unsigned index = event.keycode - 0x2d;
        if (index == 1 || index == 8) {
            return {BleKeyAction::DeadKey, index == 1 ? (shift ? uint32_t('`') : 0x00b4) :
                                                       (shift ? 0x00b0 : uint32_t('^'))};
        }
        const bool upper = (index == 2 || index == 6 || index == 7) ? shift != state.caps_lock : shift;
        return {BleKeyAction::Character, upper ? shifted[index] : plain[index]};
    }

    if (state.german && event.keycode == 0x64) {
        return {BleKeyAction::Character, shift ? uint32_t('>') : uint32_t('<')};
    }
    if (event.keycode >= 0x2d && event.keycode <= 0x38) {
        constexpr char plain[] = R"(-=[]\#;'`,./)";
        constexpr char shifted[] = R"(_+{}|~:"~<>?)";
        const unsigned index = event.keycode - 0x2d;
        return {BleKeyAction::Character, static_cast<uint32_t>(shift ? shifted[index] : plain[index])};
    }

    if (event.keycode >= 0x59 && event.keycode <= 0x63) {
        if (state.num_lock != shift) {
            constexpr char keypad[] = "1234567890.";
            const char c = keypad[event.keycode - 0x59];
            return {BleKeyAction::Character,
                    static_cast<uint32_t>(state.german && c == '.' ? ',' : c)};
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

inline BleKeyTranslation translate_ble_key(const kb_event_t &event, BleKeyState &state)
{
    auto result = translate_ble_key_raw(event, state);
    if (result.action == BleKeyAction::DeadKey && result.character == 0x00b0) {
        result.action = BleKeyAction::Character;
    }
    if (result.action == BleKeyAction::DeadKey) {
        const uint32_t previous = state.dead_key;
        state.dead_key = result.character;
        return previous ? BleKeyTranslation{BleKeyAction::Character, previous} :
                          BleKeyTranslation{BleKeyAction::None, 0};
    }
    if (!state.dead_key) return result;
    if (result.action == BleKeyAction::Backspace) {
        state.dead_key = 0;
        return {BleKeyAction::None, 0};
    }
    if (result.action == BleKeyAction::Enter) {
        state.dead_key = 0;
        return result;
    }
    if (result.action != BleKeyAction::Character) return result;
    const uint32_t accent = state.dead_key;
    state.dead_key = 0;
    if (result.character == ' ') return {BleKeyAction::Character, accent};
    constexpr char letters[] = "aeiouAEIOU";
    constexpr uint32_t acute[] = {0xe1,0xe9,0xed,0xf3,0xfa,0xc1,0xc9,0xcd,0xd3,0xda};
    constexpr uint32_t grave[] = {0xe0,0xe8,0xec,0xf2,0xf9,0xc0,0xc8,0xcc,0xd2,0xd9};
    constexpr uint32_t circumflex[] = {0xe2,0xea,0xee,0xf4,0xfb,0xc2,0xca,0xce,0xd4,0xdb};
    for (unsigned i = 0; i < sizeof(letters) - 1; ++i) {
        if (result.character == static_cast<uint32_t>(letters[i])) {
            return {BleKeyAction::Character,
                    accent == 0x00b4 ? acute[i] : accent == '`' ? grave[i] : circumflex[i]};
        }
    }
    return {BleKeyAction::Character, accent, result.character};
}
