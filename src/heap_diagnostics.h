#pragma once

#include "esp_heap_caps.h"
#include "esp_log.h"

inline bool check_game_heap(const char *stage)
{
    const bool internal = heap_caps_check_integrity(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT, true);
    const bool psram = heap_caps_check_integrity(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT, true);
    const bool all = heap_caps_check_integrity_all(true);
    ESP_LOGI("sticky_heap", "%s: internal=%s psram=%s all=%s", stage,
             internal ? "OK" : "FAIL", psram ? "OK" : "FAIL", all ? "OK" : "FAIL");
    if (!internal || !psram || !all) {
        ESP_LOGE("sticky_heap", "Heap check failed at %s; startup stopped", stage);
        return false;
    }
    return true;
}
