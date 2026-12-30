#include "game_ui.h"

#include "adventure_ui.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>

struct GameUi {
    StoryScan stories;
    GameUiCallbacks callbacks;
    void *context;
    AdventureUiModel transcript;
    lv_obj_t *screen = nullptr;
    lv_obj_t *story_list = nullptr;
    lv_obj_t *story_status = nullptr;
    lv_obj_t *reading = nullptr;
    lv_obj_t *input = nullptr;
    lv_obj_t *keyboard = nullptr;
    lv_obj_t *toggle_label = nullptr;
    lv_obj_t *status = nullptr;
    lv_obj_t *ble_status = nullptr;
    lv_obj_t *modal = nullptr;
    lv_obj_t *modal_cover = nullptr;
    lv_obj_t *sleep_cover = nullptr;
    unsigned page = 0;
    bool waiting = false;
    bool awaiting_response = false;
    bool keyboard_visible = true;
    bool slot_saving = false;
    bool quit_after_save = false;
    bool quit_save_success = false;
    unsigned overwrite_slot = 0;
    int32_t swipe_start_y = 0;
};

namespace {
constexpr unsigned per_page = 5;
constexpr unsigned lines_with_keyboard = 5;
constexpr unsigned lines_without_keyboard = 13;

std::size_t transcript_width(std::string_view text, void *)
{
    std::size_t width = 0;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const auto letter = static_cast<unsigned char>(text[i]);
        const auto next = i + 1 < text.size() ? static_cast<unsigned char>(text[i + 1]) : 0;
        width += lv_font_get_glyph_width(&lv_font_montserrat_24, letter, next);
    }
    return width;
}

lv_obj_t *button(lv_obj_t *parent, int x, int y, int w, int h, const char *text,
                 lv_event_cb_t callback, void *data)
{
    lv_obj_t *obj = lv_button_create(parent);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_style_bg_color(obj, lv_color_black(), LV_STATE_PRESSED);
    lv_obj_set_style_text_color(obj, lv_color_white(), LV_STATE_PRESSED);
    lv_obj_add_event_cb(obj, callback, LV_EVENT_CLICKED, data);
    lv_obj_t *label = lv_label_create(obj);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_16, 0);
    lv_obj_center(label);
    return obj;
}

void render_transcript(GameUi *ui)
{
    const auto lines = ui->transcript.visible_lines(
        ui->keyboard_visible ? lines_with_keyboard : lines_without_keyboard);
    std::string text;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        if (i) text += '\n';
        text += lines[i];
    }
    lv_label_set_text(ui->reading, text.c_str());
}

void set_keyboard(GameUi *ui, bool visible)
{
    ui->keyboard_visible = visible;
    lv_obj_set_height(ui->reading, visible ? 140 : 390);
    lv_obj_set_y(ui->input, visible ? 155 : 405);
    lv_obj_set_hidden(ui->keyboard, !visible);
    lv_label_set_text(ui->toggle_label, visible ? "HIDE" : "KEYS");
    render_transcript(ui);
}

void keyboard_toggle(lv_event_t *event)
{
    auto *ui = static_cast<GameUi *>(lv_event_get_user_data(event));
    set_keyboard(ui, !ui->keyboard_visible);
}

void keyboard_close(lv_event_t *event)
{
    set_keyboard(static_cast<GameUi *>(lv_event_get_user_data(event)), false);
}

void hide_confirm(lv_event_t *event)
{
    auto *keyboard = lv_event_get_current_target_obj(event);
    lv_buttonmatrix_set_button_ctrl_all(keyboard, LV_BUTTONMATRIX_CTRL_NO_REPEAT);
    const char *const *map = lv_keyboard_get_map_array(keyboard);
    unsigned count = 0;
    for (unsigned i = 0; map[i][0] != '\0'; ++i) {
        if (std::strcmp(map[i], "\n") != 0) ++count;
    }
    if (count) lv_buttonmatrix_set_button_ctrl(keyboard, count - 1, LV_BUTTONMATRIX_CTRL_HIDDEN);
}

bool submit(GameUi *ui, const char *command)
{
    if (!ui->waiting || !ui->callbacks.submit(ui->context, command)) return false;
    ui->waiting = false;
    ui->awaiting_response = true;
    lv_keyboard_set_textarea(ui->keyboard, nullptr);
    lv_obj_add_state(ui->input, LV_STATE_DISABLED);
    lv_label_set_text(ui->status, "Working...");
    game_ui_output(ui, "\n> ");
    game_ui_output(ui, command);
    game_ui_output(ui, "\n");
    lv_textarea_set_text(ui->input, "");
    return true;
}

void input_changed(lv_event_t *event)
{
    auto *input = lv_event_get_current_target_obj(event);
    if (lv_textarea_get_text(input)[0] && lv_textarea_get_placeholder_text(input)[0]) {
        lv_textarea_set_placeholder_text(input, "");
    }
}

void ready(lv_event_t *event)
{
    auto *ui = static_cast<GameUi *>(lv_event_get_user_data(event));
    submit(ui, lv_textarea_get_text(ui->input));
}

void shortcut(lv_event_t *event)
{
    auto *ui = static_cast<GameUi *>(lv_event_get_user_data(event));
    const auto *text = static_cast<const char *>(lv_obj_get_user_data(lv_event_get_target_obj(event)));
    if (submit(ui, text)) {
        char feedback[32];
        std::snprintf(feedback, sizeof(feedback), "Last: %s", text);
        lv_textarea_set_placeholder_text(ui->input, feedback);
    }
}

void transcript_touch(lv_event_t *event)
{
    auto *ui = static_cast<GameUi *>(lv_event_get_user_data(event));
    if (ui->modal) return;
    lv_indev_t *indev = lv_indev_active();
    if (!indev) return;
    lv_point_t point;
    lv_indev_get_point(indev, &point);
    if (lv_event_get_code(event) == LV_EVENT_PRESSED) {
        ui->swipe_start_y = point.y;
    } else {
        const int32_t delta = point.y - ui->swipe_start_y;
        if (delta >= 35) game_ui_scroll(ui, true);
        else if (delta <= -35) game_ui_scroll(ui, false);
    }
}

void scan_keyboard(lv_event_t *event);
void menu_open(lv_event_t *event);

void build_game(GameUi *ui)
{
    lv_obj_clean(ui->screen);
    ui->reading = lv_label_create(ui->screen);
    lv_obj_set_pos(ui->reading, 12, 8);
    lv_obj_set_width(ui->reading, 600);
    lv_obj_set_height(ui->reading, 140);
    lv_label_set_long_mode(ui->reading, LV_LABEL_LONG_CLIP);
    lv_obj_set_clickable(ui->reading, true);
    lv_obj_add_event_cb(ui->reading, transcript_touch, LV_EVENT_PRESSED, ui);
    lv_obj_add_event_cb(ui->reading, transcript_touch, LV_EVENT_RELEASED, ui);
    lv_obj_set_style_text_font(ui->reading, &lv_font_montserrat_24, 0);
    lv_label_set_text(ui->reading, "Starting interpreter...");

    ui->input = lv_textarea_create(ui->screen);
    lv_obj_set_pos(ui->input, 10, 155);
    lv_obj_set_size(ui->input, 600, 50);
    lv_textarea_set_one_line(ui->input, true);
    lv_textarea_set_max_length(ui->input, 78);
    lv_obj_set_style_text_font(ui->input, &lv_font_montserrat_24, 0);
    lv_obj_set_style_bg_color(ui->input, lv_color_white(), 0);
    lv_obj_set_style_border_color(ui->input, lv_color_black(), 0);
    lv_obj_set_style_border_width(ui->input, 2, 0);
    lv_obj_set_style_radius(ui->input, 0, 0);
    lv_obj_set_style_border_color(ui->input, lv_color_black(), LV_STATE_DISABLED);
    lv_obj_set_style_border_width(ui->input, 2, LV_STATE_DISABLED);
    lv_obj_set_style_anim_duration(ui->input, 0, LV_PART_CURSOR);
    lv_obj_set_style_anim_duration(ui->input, 0, LV_PART_CURSOR | LV_STATE_FOCUSED);
    lv_obj_set_style_text_color(ui->input, lv_color_black(), LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_add_state(ui->input, LV_STATE_DISABLED);
    lv_obj_add_event_cb(ui->input, ready, LV_EVENT_READY, ui);
    lv_obj_add_event_cb(ui->input, input_changed, LV_EVENT_VALUE_CHANGED, nullptr);

    ui->keyboard = lv_keyboard_create(ui->screen);
    lv_obj_set_size(ui->keyboard, 600, 255);
    lv_obj_align(ui->keyboard, LV_ALIGN_TOP_LEFT, 10, 215);
    lv_obj_set_style_text_font(ui->keyboard, &lv_font_montserrat_24, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(ui->keyboard, lv_color_white(), LV_PART_ITEMS);
    lv_obj_set_style_bg_color(ui->keyboard, lv_color_black(), LV_PART_ITEMS | LV_STATE_PRESSED);
    lv_obj_set_style_text_color(ui->keyboard, lv_color_white(), LV_PART_ITEMS | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(ui->keyboard, lv_color_black(), LV_PART_ITEMS);
    lv_obj_set_style_border_width(ui->keyboard, 1, LV_PART_ITEMS);
    lv_obj_set_style_radius(ui->keyboard, 0, LV_PART_ITEMS);
    lv_keyboard_set_textarea(ui->keyboard, nullptr);
    lv_obj_add_event_cb(ui->keyboard, keyboard_close, LV_EVENT_CANCEL, ui);
    lv_obj_add_event_cb(ui->keyboard, hide_confirm, LV_EVENT_VALUE_CHANGED, nullptr);
    lv_buttonmatrix_set_button_ctrl_all(ui->keyboard, LV_BUTTONMATRIX_CTRL_NO_REPEAT);
    // Hide the extra checkmark, retaining Enter.
    const char *const *map = lv_keyboard_get_map_array(ui->keyboard);
    unsigned count = 0;
    for (unsigned i = 0; map[i][0]; ++i) if (std::strcmp(map[i], "\n")) ++count;
    if (count) lv_buttonmatrix_set_button_ctrl(ui->keyboard, count - 1, LV_BUTTONMATRIX_CTRL_HIDDEN);

    const char *commands[] = {"north", "south", "west", "east", "look", "inventory"};
    const char *labels[] = {"N", "S", "W", "E", "LOOK", "INV"};
    for (int i = 0; i < 6; ++i) {
        lv_obj_t *obj = button(ui->screen, 620 + (i % 2) * 85, 215 + (i / 2) * 50,
                               80, 44, labels[i], shortcut, ui);
        lv_obj_set_user_data(obj, const_cast<char *>(commands[i]));
    }
    lv_obj_t *toggle = button(ui->screen, 620, 420, 80, 44, "HIDE", keyboard_toggle, ui);
    ui->toggle_label = lv_obj_get_child(toggle, 0);
    button(ui->screen, 705, 420, 85, 44, "MENU", menu_open, ui);
    lv_obj_t *scan_button = button(ui->screen, 620, 80, 170, 48, "BLE SCAN", scan_keyboard, ui);
    lv_obj_set_style_text_font(lv_obj_get_child(scan_button, 0), &lv_font_montserrat_16, 0);
    ui->status = lv_label_create(ui->screen);
    lv_obj_set_pos(ui->status, 620, 8);
    lv_obj_set_width(ui->status, 170);
    lv_obj_set_style_text_font(ui->status, &lv_font_montserrat_16, 0);
    lv_label_set_text(ui->status, "Starting");
    ui->ble_status = lv_label_create(ui->screen);
    lv_obj_set_pos(ui->ble_status, 620, 36);
    lv_obj_set_width(ui->ble_status, 170);
    lv_obj_set_style_text_font(ui->ble_status, &lv_font_montserrat_16, 0);
    lv_label_set_text(ui->ble_status, "Bluetooth off");
}

void select_story(lv_event_t *event)
{
    auto *ui = static_cast<GameUi *>(lv_event_get_user_data(event));
    const auto selected = static_cast<unsigned>(reinterpret_cast<uintptr_t>(
        lv_obj_get_user_data(lv_event_get_target_obj(event))));
    if (selected < ui->stories.names.size() && ui->callbacks.start(ui->context, selected)) {
        build_game(ui);
    } else {
        lv_label_set_text(ui->story_status, "Unable to start interpreter.");
    }
}

void render_stories(GameUi *ui)
{
    lv_obj_clean(ui->story_list);
    const unsigned start = ui->page * per_page;
    for (unsigned i = start; i < std::min(start + per_page, static_cast<unsigned>(ui->stories.names.size())); ++i) {
        lv_obj_t *obj = button(ui->story_list, 0, static_cast<int>(i - start) * 62, 730, 55,
                               ui->stories.names[i].c_str(), select_story, ui);
        lv_obj_set_user_data(obj, reinterpret_cast<void *>(static_cast<uintptr_t>(i)));
    }
}

void close_modal(GameUi *ui)
{
    lv_obj_delete(ui->modal_cover);
    ui->modal_cover = nullptr;
    ui->modal = nullptr;
}

void create_modal(GameUi *ui)
{
    ui->modal_cover = lv_obj_create(ui->screen);
    lv_obj_set_pos(ui->modal_cover, 0, 0);
    lv_obj_set_size(ui->modal_cover, 800, 480);
    lv_obj_set_style_bg_opa(ui->modal_cover, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(ui->modal_cover, 0, 0);
    lv_obj_set_style_pad_all(ui->modal_cover, 0, 0);
    lv_obj_set_scrollable(ui->modal_cover, false);
    ui->modal = lv_obj_create(ui->modal_cover);
    lv_obj_set_pos(ui->modal, 130, 120);
    lv_obj_set_size(ui->modal, 540, 230);
    lv_obj_set_style_bg_opa(ui->modal, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(ui->modal, lv_color_black(), 0);
    lv_obj_set_style_border_width(ui->modal, 2, 0);
    lv_obj_set_style_radius(ui->modal, 0, 0);
}

void previous(lv_event_t *event)
{
    auto *ui = static_cast<GameUi *>(lv_event_get_user_data(event));
    if (ui->page) --ui->page;
    render_stories(ui);
}
void next(lv_event_t *event)
{
    auto *ui = static_cast<GameUi *>(lv_event_get_user_data(event));
    if ((ui->page + 1) * per_page < ui->stories.names.size()) ++ui->page;
    render_stories(ui);
}

void send_slot(GameUi *ui, unsigned choice)
{
    if (ui->callbacks.slot(ui->context, choice)) {
        if (!choice) ui->quit_after_save = false;
        ui->awaiting_response = true;
        close_modal(ui);
        lv_label_set_text(ui->status, "Working...");
    }
}

void menu_back(lv_event_t *event)
{
    auto *ui = static_cast<GameUi *>(lv_event_get_user_data(event));
    close_modal(ui);
}

void menu_command(lv_event_t *event)
{
    auto *ui = static_cast<GameUi *>(lv_event_get_user_data(event));
    const auto *command = static_cast<const char *>(lv_obj_get_user_data(lv_event_get_target_obj(event)));
    if (!ui->waiting) {
        lv_label_set_text(ui->status, "Wait for game");
        return;
    }
    if (submit(ui, command)) {
        close_modal(ui);
    }
}

void quit_answer(lv_event_t *event)
{
    auto *ui = static_cast<GameUi *>(lv_event_get_user_data(event));
    const auto action = reinterpret_cast<uintptr_t>(lv_obj_get_user_data(lv_event_get_target_obj(event)));
    if (action == 0) {
        menu_back(event);
    } else if (action == 1) {
        ui->quit_after_save = true;
        ui->quit_save_success = false;
        if (submit(ui, "save")) {
            close_modal(ui);
        } else {
            ui->quit_after_save = false;
        }
    } else if (submit(ui, "/quit")) {
        close_modal(ui);
    }
}

void quit_prompt(lv_event_t *event)
{
    auto *ui = static_cast<GameUi *>(lv_event_get_user_data(event));
    if (!ui->waiting) {
        lv_label_set_text(ui->status, "Wait for game");
        return;
    }
    lv_obj_clean(ui->modal);
    lv_obj_t *label = lv_label_create(ui->modal);
    lv_label_set_text(label, "Save before quitting?");
    lv_obj_set_pos(label, 10, 10);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_24, 0);
    const char *names[] = {"CANCEL", "SAVE", "QUIT"};
    for (unsigned i = 0; i < 3; ++i) {
        lv_obj_t *obj = button(ui->modal, 20 + i * 160, 80, 145, 60, names[i], quit_answer, ui);
        lv_obj_set_user_data(obj, reinterpret_cast<void *>(static_cast<uintptr_t>(i)));
    }
}

void menu_open(lv_event_t *event)
{
    auto *ui = static_cast<GameUi *>(lv_event_get_user_data(event));
    if (ui->modal) return;
    create_modal(ui);
    lv_obj_t *label = lv_label_create(ui->modal);
    lv_label_set_text(label, "GAME MENU");
    lv_obj_set_style_text_font(label, &lv_font_montserrat_24, 0);
    lv_obj_set_pos(label, 10, 10);
    lv_obj_t *save = button(ui->modal, 0, 80, 115, 60, "SAVE", menu_command, ui);
    lv_obj_set_user_data(save, const_cast<char *>("save"));
    lv_obj_t *load = button(ui->modal, 125, 80, 115, 60, "LOAD", menu_command, ui);
    lv_obj_set_user_data(load, const_cast<char *>("restore"));
    button(ui->modal, 250, 80, 115, 60, "QUIT", quit_prompt, ui);
    button(ui->modal, 375, 80, 115, 60, "BACK", menu_back, ui);
}

void overwrite_answer(lv_event_t *event)
{
    auto *ui = static_cast<GameUi *>(lv_event_get_user_data(event));
    const bool yes = reinterpret_cast<uintptr_t>(
        lv_obj_get_user_data(lv_event_get_target_obj(event))) != 0;
    if (yes) send_slot(ui, ui->overwrite_slot | 0x100U);
    else {
        close_modal(ui);
        game_ui_choose_slot(ui, true);
    }
}

void choose_slot(lv_event_t *event)
{
    auto *ui = static_cast<GameUi *>(lv_event_get_user_data(event));
    auto choice = static_cast<unsigned>(reinterpret_cast<uintptr_t>(
        lv_obj_get_user_data(lv_event_get_target_obj(event))));
    if (choice && ui->slot_saving && ui->callbacks.slot_state &&
        ui->callbacks.slot_state(ui->context, choice) == SlotState::Occupied) {
        ui->overwrite_slot = choice;
        lv_obj_clean(ui->modal);
        lv_obj_t *label = lv_label_create(ui->modal);
        lv_label_set_text_fmt(label, "Slot %u is in use. Overwrite?", choice);
        lv_obj_set_style_text_font(label, &lv_font_montserrat_24, 0);
        lv_obj_set_pos(label, 10, 10);
        lv_obj_t *no = button(ui->modal, 80, 80, 145, 60, "CANCEL", overwrite_answer, ui);
        lv_obj_set_user_data(no, nullptr);
        lv_obj_t *yes = button(ui->modal, 260, 80, 145, 60, "OVERWRITE", overwrite_answer, ui);
        lv_obj_set_user_data(yes, reinterpret_cast<void *>(1));
    } else {
        send_slot(ui, choice);
    }
}

void scan_keyboard(lv_event_t *event)
{
    auto *ui = static_cast<GameUi *>(lv_event_get_user_data(event));
    lv_label_set_text(ui->ble_status, ui->callbacks.scan_keyboard &&
                      ui->callbacks.scan_keyboard(ui->context)
                          ? "Starting BLE scan..."
                          : "Bluetooth unavailable");
}
}

GameUi *game_ui_create(const StoryScan &stories, GameUiCallbacks callbacks, void *context)
{
    auto *ui = new GameUi;
    ui->stories = stories;
    ui->callbacks = callbacks;
    ui->context = context;
    ui->screen = lv_screen_active();
    lv_obj_set_style_bg_color(ui->screen, lv_color_white(), 0);
    lv_obj_set_style_text_color(ui->screen, lv_color_black(), 0);
    lv_obj_t *title = lv_label_create(ui->screen);
    lv_label_set_text(title, "STICKY Z-MACHINE: SELECT STORY");
    lv_obj_set_pos(title, 20, 12);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_24, 0);
    ui->story_status = lv_label_create(ui->screen);
    lv_obj_set_pos(ui->story_status, 20, 48);
    lv_obj_set_width(ui->story_status, 760);
    lv_obj_set_style_text_font(ui->story_status, &lv_font_montserrat_16, 0);
    lv_label_set_text(ui->story_status, stories.message.c_str());
    ui->story_list = lv_obj_create(ui->screen);
    lv_obj_set_pos(ui->story_list, 20, 76);
    lv_obj_set_size(ui->story_list, 760, 320);
    lv_obj_set_style_pad_all(ui->story_list, 0, 0);
    lv_obj_set_style_border_width(ui->story_list, 0, 0);
    button(ui->screen, 20, 410, 140, 50, "PREV", previous, ui);
    button(ui->screen, 180, 410, 140, 50, "NEXT", next, ui);
    render_stories(ui);
    return ui;
}

void game_ui_output(GameUi *ui, const char *text)
{
    if (!ui->reading) return;
    std::string ascii;
    while (*text) {
        const unsigned char c = static_cast<unsigned char>(*text++);
        ascii += c >= 128 ? '?' : static_cast<char>(c);
    }
    ui->transcript.append_text_fitted(ascii, 590, transcript_width, nullptr);
    render_transcript(ui);
}

void game_ui_waiting(GameUi *ui)
{
    ui->waiting = true;
    ui->awaiting_response = false;
    lv_keyboard_set_textarea(ui->keyboard, ui->input);
    lv_obj_remove_state(ui->input, LV_STATE_DISABLED);
    lv_label_set_text(ui->status, "Tap; wait");
    if (ui->quit_after_save) {
        const bool quit = ui->quit_save_success;
        ui->quit_after_save = false;
        ui->quit_save_success = false;
        if (quit) submit(ui, "/quit");
    }
}

void game_ui_save_result(GameUi *ui, bool success)
{
    if (ui->quit_after_save) ui->quit_save_success = success;
}

void game_ui_choose_slot(GameUi *ui, bool saving)
{
    ui->slot_saving = saving;
    ui->awaiting_response = false;
    create_modal(ui);
    lv_obj_t *label = lv_label_create(ui->modal);
    lv_label_set_text(label, saving ? "Save: choose a slot" :
                                      "Restore: choose a slot");
    lv_obj_set_style_text_font(label, &lv_font_montserrat_24, 0);
    lv_obj_set_pos(label, 10, 10);
    for (unsigned i = 0; i < 4; ++i) {
        char name[32] = "CANCEL";
        SlotState state = SlotState::Empty;
        if (i) {
            state = ui->callbacks.slot_state ? ui->callbacks.slot_state(ui->context, i) : SlotState::Error;
            const char *description = state == SlotState::Empty ? "FREE" :
                                      state == SlotState::Occupied ? "USED" :
                                      state == SlotState::Recovery ? "CHECK" : "ERROR";
            std::snprintf(name, sizeof(name), "SLOT %u\n%s", i, description);
        }
        lv_obj_t *obj = button(ui->modal, static_cast<int>(i) * 125, 80, 115, 80,
                               name, choose_slot, ui);
        lv_obj_set_style_pad_all(obj, 4, 0);
        if (i) lv_obj_set_style_text_font(lv_obj_get_child(obj, 0), &lv_font_montserrat_24, 0);
        lv_obj_set_user_data(obj, reinterpret_cast<void *>(static_cast<uintptr_t>(i)));
        if (i && (state == SlotState::Recovery || state == SlotState::Error ||
                  (!saving && state == SlotState::Empty))) lv_obj_add_state(obj, LV_STATE_DISABLED);
    }
}

bool game_ui_awaiting_response(const GameUi *ui)
{
    return ui->awaiting_response;
}

void game_ui_finished(GameUi *ui, const char *message)
{
    ui->waiting = false;
    ui->awaiting_response = false;
    lv_keyboard_set_textarea(ui->keyboard, nullptr);
    lv_obj_add_state(ui->input, LV_STATE_DISABLED);
    game_ui_output(ui, message);
    lv_label_set_text(ui->status, "Restart");
}

void game_ui_keyboard_action(GameUi *ui, GameKeyboardAction action, char character)
{
    if (!ui->waiting || ui->modal) return;
    switch (action) {
    case GameKeyboardAction::Character:
        lv_textarea_add_char(ui->input, character);
        break;
    case GameKeyboardAction::Backspace:
        lv_textarea_delete_char(ui->input);
        break;
    case GameKeyboardAction::Delete:
        lv_textarea_delete_char_forward(ui->input);
        break;
    case GameKeyboardAction::Left:
        lv_textarea_cursor_left(ui->input);
        break;
    case GameKeyboardAction::Right:
        lv_textarea_cursor_right(ui->input);
        break;
    case GameKeyboardAction::Enter:
        lv_obj_send_event(ui->input, LV_EVENT_READY, nullptr);
        break;
    }
}

void game_ui_ble_status(GameUi *ui, const char *status)
{
    if (ui->ble_status) lv_label_set_text(ui->ble_status, status);
}

void game_ui_ble_passkey(GameUi *ui, bool visible, uint32_t passkey)
{
    if (!ui->ble_status) return;
    if (!visible) {
        lv_label_set_text(ui->ble_status, "Pairing finished");
        return;
    }
    char message[48];
    std::snprintf(message, sizeof(message), "Pair code:\n%06lu\nType on keyboard",
                  static_cast<unsigned long>(passkey));
    lv_label_set_text(ui->ble_status, message);
}

void game_ui_scroll(GameUi *ui, bool older)
{
    if (!ui->reading || ui->modal) return;
    if (older) ui->transcript.scroll_older(5, ui->keyboard_visible ? lines_with_keyboard : lines_without_keyboard);
    else ui->transcript.scroll_newer(5);
    render_transcript(ui);
}

const char *game_ui_text(GameUi *ui)
{
    return ui->reading ? lv_label_get_text(ui->reading) : "";
}

const char *game_ui_input(GameUi *ui)
{
    return ui->input ? lv_textarea_get_text(ui->input) : "";
}

void game_ui_sleep_screen(GameUi *ui, bool visible)
{
    if (!visible) {
        if (ui->sleep_cover) lv_obj_delete(ui->sleep_cover);
        ui->sleep_cover = nullptr;
        return;
    }
    if (ui->sleep_cover) return;
    lv_obj_t *cover = lv_obj_create(lv_layer_top());
    ui->sleep_cover = cover;
    lv_obj_set_pos(cover, 0, 0);
    lv_obj_set_size(cover, 800, 480);
    lv_obj_set_style_radius(cover, 0, 0);
    lv_obj_set_style_border_width(cover, 0, 0);
    lv_obj_set_style_pad_all(cover, 0, 0);
    lv_obj_set_style_bg_color(cover, lv_color_white(), 0);
    lv_obj_set_style_text_color(cover, lv_color_black(), 0);
    lv_obj_set_scrollable(cover, false);

    // A white house with a boarded front door and a small mailbox.
    static const lv_point_precise_t roof[] = {{230, 170}, {400, 80}, {570, 170}, {230, 170}};
    static const lv_point_precise_t ground[] = {{80, 330}, {720, 330}};
    static const lv_point_precise_t boards[][2] = {
        {{372, 258}, {428, 270}}, {{372, 290}, {428, 278}}, {{372, 306}, {428, 318}}};
    auto line = [cover](const lv_point_precise_t *points, unsigned count) {
        lv_obj_t *obj = lv_line_create(cover);
        lv_line_set_points(obj, points, count);
        lv_obj_set_style_line_width(obj, 4, 0);
        lv_obj_set_style_line_color(obj, lv_color_black(), 0);
    };
    auto box = [cover](int x, int y, int w, int h, bool filled) {
        lv_obj_t *obj = lv_obj_create(cover);
        lv_obj_set_pos(obj, x, y);
        lv_obj_set_size(obj, w, h);
        lv_obj_set_style_radius(obj, 0, 0);
        lv_obj_set_style_pad_all(obj, 0, 0);
        lv_obj_set_style_border_width(obj, 4, 0);
        lv_obj_set_style_border_color(obj, lv_color_black(), 0);
        lv_obj_set_style_bg_color(obj, filled ? lv_color_black() : lv_color_white(), 0);
    };
    line(roof, 4);
    box(250, 168, 300, 164, false);
    box(275, 200, 55, 55, false);
    box(470, 200, 55, 55, false);
    box(368, 245, 64, 87, false);
    for (const auto &board : boards) line(board, 2);
    box(630, 290, 8, 42, true);
    box(605, 260, 60, 34, false);
    line(ground, 2);

    lv_obj_t *title = lv_label_create(cover);
    lv_label_set_text(title, "Sleeping");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_24, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 360);
    lv_obj_t *hint = lv_label_create(cover);
    lv_label_set_text(hint, "Press the top button to wake");
    lv_obj_set_style_text_font(hint, &lv_font_montserrat_24, 0);
    lv_obj_align(hint, LV_ALIGN_TOP_MID, 0, 400);
}

void game_ui_slot_rect(GameUi *ui, unsigned slot, int *rect)
{
    lv_area_t area = {};
    if (ui->modal && slot <= 3) lv_obj_get_coords(lv_obj_get_child(ui->modal, slot + 1), &area);
    rect[0] = area.x1; rect[1] = area.y1;
    rect[2] = area.x2; rect[3] = area.y2;
}
