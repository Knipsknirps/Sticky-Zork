#pragma once

#include <cstddef>
#include <cstdint>

struct MonoDirtyArea {
    std::size_t x, y, width, height;
};

inline bool mono_dirty_area(const uint8_t *old_image, const uint8_t *new_image,
                            std::size_t width, std::size_t height, MonoDirtyArea &area)
{
    const std::size_t stride = width / 8;
    std::size_t left = stride, right = 0, top = height, bottom = 0;
    bool changed = false;
    for (std::size_t y = 0; y < height; ++y) {
        for (std::size_t x = 0; x < stride; ++x) {
            if (old_image[y * stride + x] == new_image[y * stride + x]) continue;
            if (x < left) left = x;
            if (x > right) right = x;
            if (y < top) top = y;
            bottom = y;
            changed = true;
        }
    }
    if (changed) area = {left * 8, top, (right - left + 1) * 8, bottom - top + 1};
    return changed;
}
