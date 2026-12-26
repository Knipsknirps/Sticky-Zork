#include "rgb565_mono.h"

#include <cassert>
#include <cstdint>

int main()
{
    const uint16_t pixels[] = {
        0x0000, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff,
        0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0x0000,
    };
    uint8_t result[4] = {};
    rgb565_to_panel_mono(pixels, result, 9, 2);
    assert(result[0] == 0x7f);
    assert(result[1] == 0x80);
    assert(result[2] == 0xff);
    assert(result[3] == 0x00);
}
