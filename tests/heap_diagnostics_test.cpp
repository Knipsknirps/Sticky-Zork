#include <cassert>
#include <cstring>
#include <vector>

#include "heap_diagnostics.h"

namespace {
bool internal_ok = true;
unsigned region_count = 0;
bool truncated_logged = false;
std::vector<intptr_t> checked;
}

void fake_heap_log(const char *, const char *format, ...)
{
    if (std::strcmp(format, "Internal region list truncated") == 0) truncated_logged = true;
}

bool heap_caps_check_integrity(uint32_t caps, bool print_errors)
{
    assert(print_errors);
    if (caps == (MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)) return internal_ok;
    assert(caps == (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    return true;
}

bool heap_caps_check_integrity_all(bool print_errors)
{
    assert(print_errors);
    return internal_ok;
}

bool heap_caps_check_integrity_addr(intptr_t addr, bool print_errors)
{
    assert(print_errors);
    checked.push_back(addr);
    return true;
}

void heap_caps_walk(uint32_t caps, heap_caps_walker_cb_t callback, void *data)
{
    assert(caps == (MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    for (unsigned i = 0; i < region_count; ++i) {
        const intptr_t start = 0x1000 + i * 0x1000;
        const walker_heap_into_t heap{start, start + 0x2000};
        const walker_block_info_t first{reinterpret_cast<void *>(start + 0x1000), 16, true};
        assert(!callback(heap, first, data));
    }
}

int main()
{
    assert(check_game_heap("healthy"));
    assert(checked.empty());

    internal_ok = false;
    region_count = 2;
    assert(!check_game_heap("failed"));
    assert((checked == std::vector<intptr_t>{0x1000, 0x2000}));

    checked.clear();
    region_count = 17;
    assert(!check_game_heap("many regions"));
    assert(checked.size() == 16);
    assert(truncated_logged);
}
