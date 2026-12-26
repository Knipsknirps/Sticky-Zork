#pragma once

#include <stdint.h>

enum class BleLayout : uint8_t { Unknown = 0, Us = 1, German = 2 };

inline BleLayout ble_layout_from_country(uint8_t country)
{
    switch (country) {
    case 9: return BleLayout::German;
    case 33: return BleLayout::Us;
    default: return BleLayout::Unknown;
    }
}

inline BleLayout ble_layout_from_saved(uint8_t value)
{
    switch (value) {
    case 1: return BleLayout::Us;
    case 2: return BleLayout::German;
    default: return BleLayout::Unknown;
    }
}
