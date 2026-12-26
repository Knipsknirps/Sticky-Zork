#ifdef STICKY_LVGL_PROTOTYPE

#include "keyboard_ui.h"

#include <cstring>

LV_FONT_DECLARE(sticky_input_font)

namespace {
KeyboardUi ui;

uint32_t keyboard_button_count(lv_obj_t *keyboard)
{
    const char * const *map = lv_keyboard_get_map_array(keyboard);
    uint32_t count = 0;
    for (uint32_t i = 0; map[i][0] != '\0'; ++i) {
        if (std::strcmp(map[i], "\n") != 0) {
            ++count;
        }
    }
    return count;
}

void set_keyboard_visible(KeyboardUi *state, bool visible)
{
    if (visible) {
        lv_obj_remove_flag(state->keyboard, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(state->toggle_label, "HIDE");
    } else {
        lv_obj_add_flag(state->keyboard, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(state->toggle_label, "KEYBOARD");
    }
}

void toggle_keyboard(lv_event_t *event)
{
    auto *state = static_cast<KeyboardUi *>(lv_event_get_user_data(event));
    set_keyboard_visible(state, lv_obj_has_flag(state->keyboard, LV_OBJ_FLAG_HIDDEN));
}

void close_keyboard(lv_event_t *event)
{
    auto *state = static_cast<KeyboardUi *>(lv_event_get_user_data(event));
    set_keyboard_visible(state, false);
}

void hide_duplicate_confirm(lv_event_t *event)
{
    auto *keyboard = lv_event_get_current_target_obj(event);
    const uint32_t count = keyboard_button_count(keyboard);
    if (count > 0) {
        lv_buttonmatrix_set_button_ctrl(keyboard, count - 1, LV_BUTTONMATRIX_CTRL_HIDDEN);
        lv_buttonmatrix_set_button_width(keyboard, count - 1, 1);
    }
}
}

KeyboardUi *create_keyboard_ui()
{
    lv_obj_t *screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, lv_color_white(), 0);
    lv_obj_set_style_text_color(screen, lv_color_black(), 0);
    lv_obj_set_style_text_font(screen, &lv_font_montserrat_24, 0);

    lv_obj_t *title = lv_label_create(screen);
    lv_label_set_text(title, "STICKY KEYBOARD TEST");
    lv_obj_set_pos(title, 20, 12);

    lv_obj_t *intro = lv_label_create(screen);
    lv_label_set_text(intro, "Tap text to move cursor. Enter submits.");
    lv_obj_set_pos(intro, 20, 46);

    ui.bluetooth_scan = lv_button_create(screen);
    lv_obj_set_pos(ui.bluetooth_scan, 630, 14);
    lv_obj_set_size(ui.bluetooth_scan, 150, 50);
    lv_obj_t *scan_label = lv_label_create(ui.bluetooth_scan);
    lv_label_set_text(scan_label, "BLE SCAN");
    lv_obj_set_style_text_font(scan_label, &lv_font_montserrat_16, 0);
    lv_obj_center(scan_label);

    ui.bluetooth_status = lv_label_create(screen);
    lv_obj_set_pos(ui.bluetooth_status, 630, 70);
    lv_obj_set_size(ui.bluetooth_status, 155, 140);
    lv_obj_set_style_text_font(ui.bluetooth_status, &lv_font_montserrat_16, 0);
    lv_label_set_text(ui.bluetooth_status, "Bluetooth off");

    ui.layout_status = lv_label_create(screen);
    lv_obj_set_pos(ui.layout_status, 630, 220);
    lv_obj_set_size(ui.layout_status, 155, 55);
    lv_obj_set_style_text_font(ui.layout_status, &lv_font_montserrat_16, 0);
    lv_label_set_text(ui.layout_status, "Keyboard layout");
    lv_obj_add_flag(ui.layout_status, LV_OBJ_FLAG_HIDDEN);
    ui.layout_de = lv_button_create(screen);
    lv_obj_set_pos(ui.layout_de, 630, 280);
    lv_obj_set_size(ui.layout_de, 150, 45);
    lv_obj_t *de_label = lv_label_create(ui.layout_de);
    lv_label_set_text(de_label, "DE QWERTZ");
    lv_obj_set_style_text_font(de_label, &lv_font_montserrat_16, 0);
    lv_obj_center(de_label);
    lv_obj_add_flag(ui.layout_de, LV_OBJ_FLAG_HIDDEN);
    ui.layout_us = lv_button_create(screen);
    lv_obj_set_pos(ui.layout_us, 630, 335);
    lv_obj_set_size(ui.layout_us, 150, 45);
    lv_obj_t *us_label = lv_label_create(ui.layout_us);
    lv_label_set_text(us_label, "US QWERTY");
    lv_obj_set_style_text_font(us_label, &lv_font_montserrat_16, 0);
    lv_obj_center(us_label);
    lv_obj_add_flag(ui.layout_us, LV_OBJ_FLAG_HIDDEN);

    ui.input = lv_textarea_create(screen);
    lv_obj_set_style_text_font(ui.input, &sticky_input_font, 0);
    lv_obj_set_pos(ui.input, 15, 80);
    lv_obj_set_size(ui.input, 590, 60);
    lv_textarea_set_one_line(ui.input, true);
    lv_textarea_set_max_length(ui.input, 78);
    lv_textarea_set_text(ui.input, "open chest");
    lv_textarea_set_cursor_click_pos(ui.input, true);
    lv_obj_set_style_anim_duration(ui.input, 0, LV_PART_CURSOR);
    lv_obj_set_style_border_color(ui.input, lv_color_black(), 0);
    lv_obj_set_style_border_width(ui.input, 1, 0);

    ui.keyboard = lv_keyboard_create(screen);
    lv_obj_set_size(ui.keyboard, 600, 290);
    lv_obj_align(ui.keyboard, LV_ALIGN_TOP_LEFT, 10, 170);
    lv_obj_set_style_text_font(ui.keyboard, &lv_font_montserrat_24, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(ui.keyboard, lv_color_white(), LV_PART_ITEMS);
    lv_obj_set_style_border_color(ui.keyboard, lv_color_black(), LV_PART_ITEMS);
    lv_obj_set_style_border_width(ui.keyboard, 1, LV_PART_ITEMS);
    lv_obj_set_style_radius(ui.keyboard, 0, LV_PART_ITEMS);
    lv_keyboard_set_textarea(ui.keyboard, ui.input);
    lv_obj_add_event_cb(ui.keyboard, close_keyboard, LV_EVENT_CANCEL, &ui);
    lv_obj_add_event_cb(ui.keyboard, hide_duplicate_confirm, LV_EVENT_VALUE_CHANGED, nullptr);
    const uint32_t button_count = keyboard_button_count(ui.keyboard);
    if (button_count > 0) {
        lv_buttonmatrix_set_button_ctrl(
            ui.keyboard, button_count - 1, LV_BUTTONMATRIX_CTRL_HIDDEN);
        lv_buttonmatrix_set_button_width(ui.keyboard, button_count - 1, 1);
    }

    ui.toggle = lv_button_create(screen);
    lv_obj_set_pos(ui.toggle, 630, 400);
    lv_obj_set_size(ui.toggle, 150, 55);
    lv_obj_add_event_cb(ui.toggle, toggle_keyboard, LV_EVENT_CLICKED, &ui);
    ui.toggle_label = lv_label_create(ui.toggle);
    lv_label_set_text(ui.toggle_label, "HIDE");
    lv_obj_center(ui.toggle_label);
    return &ui;
}

void keyboard_ui_insert_codepoint(lv_obj_t *input, uint32_t c)
{
    char text[4] = {};
    if (c < 0x80) {
        text[0] = static_cast<char>(c);
    } else if (c < 0x800) {
        text[0] = static_cast<char>(0xc0 | (c >> 6));
        text[1] = static_cast<char>(0x80 | (c & 0x3f));
    } else {
        text[0] = static_cast<char>(0xe0 | (c >> 12));
        text[1] = static_cast<char>(0x80 | ((c >> 6) & 0x3f));
        text[2] = static_cast<char>(0x80 | (c & 0x3f));
    }
    lv_textarea_add_text(input, text);
}

#endif
