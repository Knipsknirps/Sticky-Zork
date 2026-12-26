#pragma once

#include "lvgl.h"

struct KeyboardUi {
    lv_obj_t *input;
    lv_obj_t *keyboard;
    lv_obj_t *toggle;
    lv_obj_t *toggle_label;
    lv_obj_t *bluetooth_scan;
    lv_obj_t *bluetooth_status;
    lv_obj_t *layout_status;
    lv_obj_t *layout_us;
    lv_obj_t *layout_de;
};

KeyboardUi *create_keyboard_ui();
void keyboard_ui_insert_codepoint(lv_obj_t *input, uint32_t codepoint);
