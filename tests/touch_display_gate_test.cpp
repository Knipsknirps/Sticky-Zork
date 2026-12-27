#include "touch_display_gate.h"

#include <cassert>

int main()
{
    TouchDisplayGate gate;
    assert(!gate.update(false, true));
    assert(gate.update(true, true));
    assert(gate.update(true, false));
    assert(!gate.update(false, false));
    assert(!gate.update(true, false));
    assert(!gate.update(true, true));
    assert(!gate.update(false, true));
    assert(gate.update(true, true));
    assert(!gate.update(false, true));
}
