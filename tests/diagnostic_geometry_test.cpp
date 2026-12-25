#include "diagnostic_geometry.h"

#include <cassert>

int main()
{
    TouchPosition top_right = touch_to_screen(0, 0);
    assert(top_right.x == 799 && top_right.y == 479);
    TouchPosition bottom_left = touch_to_screen(800, 480);
    assert(bottom_left.x == 0 && bottom_left.y == 0);
    TouchPosition middle = touch_to_screen(400, 240);
    assert(middle.x == 399 && middle.y == 240);
    TouchPosition clipped = touch_to_screen(900, -1);
    assert(clipped.x == 799 && clipped.y == 0);
}
