#include "canvas.h"
#include "panel_image.h"

#include <cassert>
#include <cstdint>

int main()
{
    uint8_t gray[8] = {};
    uint8_t mono[4] = {};
    Canvas canvas(16, 2, gray, sizeof(gray));
    canvas.clear(GrayLevel::White);
    canvas.draw_pixel(0, 0, GrayLevel::Black);
    canvas.draw_pixel(15, 0, GrayLevel::DarkGray);
    canvas.draw_pixel(8, 1, GrayLevel::Black);
    canvas.draw_pixel(7, 1, GrayLevel::LightGray);
    make_panel_image(canvas, mono);
    assert(mono[0] == 0xfe);
    assert(mono[1] == 0xff);
    assert(mono[2] == 0x7f);
    assert(mono[3] == 0xfe);
}
