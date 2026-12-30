#pragma once

void fake_heap_log(const char *tag, const char *format, ...);
#define ESP_LOGI(...) fake_heap_log(__VA_ARGS__)
#define ESP_LOGE(...) fake_heap_log(__VA_ARGS__)
