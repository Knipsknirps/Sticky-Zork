#pragma once

#include "esp_heap_caps.h"
#include "esp_log.h"

struct HeapRegionList {
    intptr_t addresses[16];
    unsigned count;
    bool truncated;
};

inline bool collect_heap_region(walker_heap_into_t heap, walker_block_info_t, void *data)
{
    auto &regions = *static_cast<HeapRegionList *>(data);
    if (regions.count < sizeof(regions.addresses) / sizeof(regions.addresses[0])) {
        // A DMA pool may be nested inside a parent heap's first block.
        regions.addresses[regions.count++] = heap.start;
    } else {
        regions.truncated = true;
    }
    return false;
}

inline bool check_game_heap(const char *stage)
{
    const bool internal = heap_caps_check_integrity(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT, true);
    const bool psram = heap_caps_check_integrity(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT, true);
    const bool all = heap_caps_check_integrity_all(true);
    ESP_LOGI("sticky_heap", "%s: internal=%s psram=%s all=%s", stage,
             internal ? "OK" : "FAIL", psram ? "OK" : "FAIL", all ? "OK" : "FAIL");
    if (!internal || !psram || !all) {
        ESP_LOGE("sticky_heap", "Heap check failed at %s; startup stopped", stage);
        if (!internal) {
            HeapRegionList regions = {};
            heap_caps_walk(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT, collect_heap_region, &regions);
            for (unsigned i = 0; i < regions.count; ++i) {
                const bool valid = heap_caps_check_integrity_addr(regions.addresses[i], true);
                ESP_LOGI("sticky_heap", "internal region at 0x%08lx: %s",
                         static_cast<unsigned long>(regions.addresses[i]), valid ? "OK" : "FAIL");
            }
            if (regions.truncated) ESP_LOGE("sticky_heap", "Internal region list truncated");
        }
        return false;
    }
    return true;
}
