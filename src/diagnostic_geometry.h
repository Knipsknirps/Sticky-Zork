#pragma once

#include <algorithm>

struct TouchPosition {
    int x;
    int y;
};

inline TouchPosition touch_to_screen(int controller_x, int controller_y)
{
    controller_x = std::clamp(controller_x, 0, 800);
    controller_y = std::clamp(controller_y, 0, 480);
    return {(480 - controller_y) * 799 / 480,
            479 - controller_x * 479 / 800};
}
