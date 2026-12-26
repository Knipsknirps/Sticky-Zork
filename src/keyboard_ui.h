#pragma once

#include "lvgl.h"

struct KeyboardUi {
    lv_obj_t *input;
    lv_obj_t *keyboard;
    lv_obj_t *toggle;
    lv_obj_t *toggle_label;
};

KeyboardUi *create_keyboard_ui();
