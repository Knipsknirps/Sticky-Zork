#pragma once

#include <cstddef>
#include <cstdint>

constexpr uint32_t MALLOC_CAP_INTERNAL = 1;
constexpr uint32_t MALLOC_CAP_8BIT = 2;
constexpr uint32_t MALLOC_CAP_SPIRAM = 4;

struct walker_heap_into_t { intptr_t start; intptr_t end; };
struct walker_block_info_t { void *ptr; size_t size; bool used; };
using heap_caps_walker_cb_t = bool (*)(walker_heap_into_t, walker_block_info_t, void *);

bool heap_caps_check_integrity(uint32_t caps, bool print_errors);
bool heap_caps_check_integrity_all(bool print_errors);
bool heap_caps_check_integrity_addr(intptr_t addr, bool print_errors);
void heap_caps_walk(uint32_t caps, heap_caps_walker_cb_t callback, void *data);
