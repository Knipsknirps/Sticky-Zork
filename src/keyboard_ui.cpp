#ifdef STICKY_LVGL_PROTOTYPE

#include "keyboard_ui.h"

namespace {
KeyboardUi ui;

void toggle_keyboard(lv_event_t *event)
{
    auto *state = static_cast<KeyboardUi *>(lv_event_get_user_data(event));
    if (lv_obj_has_flag(state->keyboard, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_remove_flag(state->keyboard, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(state->toggle_label, "HIDE");
    } else {
        lv_obj_add_flag(state->keyboard, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(state->toggle_label, "KEYBOARD");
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
    lv_label_set_text(intro, "Touch the text to move the cursor.");
    lv_obj_set_pos(intro, 20, 46);

    ui.input = lv_textarea_create(screen);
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

    ui.toggle = lv_button_create(screen);
    lv_obj_set_pos(ui.toggle, 630, 400);
    lv_obj_set_size(ui.toggle, 150, 55);
    lv_obj_add_event_cb(ui.toggle, toggle_keyboard, LV_EVENT_CLICKED, &ui);
    ui.toggle_label = lv_label_create(ui.toggle);
    lv_label_set_text(ui.toggle_label, "HIDE");
    lv_obj_center(ui.toggle_label);
    return &ui;
}

#endif
