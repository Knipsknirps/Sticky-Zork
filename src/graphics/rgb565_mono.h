#pragma once

#include <cstddef>
#include <cstdint>

inline void rgb565_to_panel_mono(const uint16_t *pixels, uint8_t *output,
                                 std::size_t width, std::size_t height)
{
    const std::size_t stride = (width + 7) / 8;
    for (std::size_t y = 0; y < height; ++y) {
        for (std::size_t byte = 0; byte < stride; ++byte) {
            uint8_t value = 0;
            for (std::size_t bit = 0; bit < 8; ++bit) {
                const std::size_t x = byte * 8 + bit;
                if (x >= width) {
                    continue;
                }
                const uint16_t color = pixels[(height - 1 - y) * width + width - 1 - x];
                const unsigned r = (color >> 11) & 31;
                const unsigned g = (color >> 5) & 63;
                const unsigned b = color & 31;
                if (r * 299U * 63U + g * 587U * 31U + b * 114U * 63U >=
                    500U * 31U * 63U) {
                    value |= static_cast<uint8_t>(0x80U >> bit);
                }
            }
            output[y * stride + byte] = value;
        }
    }
}
