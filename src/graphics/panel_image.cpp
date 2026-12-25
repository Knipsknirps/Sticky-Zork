#include "panel_image.h"

#include <cstring>

#include "canvas.h"

void make_panel_image(const Canvas &canvas, uint8_t *destination)
{
    const int width = canvas.width();
    const int height = canvas.height();
    const int stride = (width + 7) / 8;
    std::memset(destination, 0, stride * height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (canvas.pixel_at(width - 1 - x, height - 1 - y) >= GrayLevel::LightGray) {
                destination[y * stride + x / 8] |= 1U << (7 - x % 8);
            }
        }
    }
}
