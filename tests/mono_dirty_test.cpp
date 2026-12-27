#include "mono_dirty.h"

#include <cassert>
#include <cstdint>

int main()
{
    uint8_t before[16] = {};
    uint8_t after[16] = {};
    MonoDirtyArea area = {};
    assert(!mono_dirty_area(before, after, 32, 4, area));
    after[1 * 4 + 2] = 0x80;
    assert(mono_dirty_area(before, after, 32, 4, area));
    assert(area.x == 16 && area.y == 1 && area.width == 8 && area.height == 1);
    after[3 * 4] = 1;
    assert(mono_dirty_area(before, after, 32, 4, area));
    assert(area.x == 0 && area.y == 1 && area.width == 24 && area.height == 3);
    after[3] = 1;
    assert(mono_dirty_area(before, after, 32, 4, area));
    assert(area.x == 0 && area.y == 0 && area.width == 32 && area.height == 4);
}
