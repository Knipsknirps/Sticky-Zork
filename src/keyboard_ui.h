#pragma once

#include "lvgl.h"

struct KeyboardUi {
    lv_obj_t *input;
    lv_obj_t *keyboard;
    lv_obj_t *toggle;
    lv_obj_t *toggle_label;
    lv_obj_t *bluetooth_scan;
    lv_obj_t *bluetooth_status;
};

KeyboardUi *create_keyboard_ui();
