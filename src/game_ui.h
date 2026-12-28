#pragma once

#include <stdint.h>

#include "game_storage.h"
#include "lvgl.h"

struct GameUi;
struct GameUiCallbacks {
    bool (*start)(void *, unsigned);
    bool (*submit)(void *, const char *);
    bool (*slot)(void *, unsigned);
    bool (*scan_keyboard)(void *);
    SlotState (*slot_state)(void *, unsigned);
};

enum class GameKeyboardAction { Character, Backspace, Delete, Left, Right, Enter };

GameUi *game_ui_create(const StoryScan &stories, GameUiCallbacks callbacks, void *context);
void game_ui_output(GameUi *ui, const char *text);
void game_ui_waiting(GameUi *ui);
void game_ui_save_result(GameUi *ui, bool success);
void game_ui_choose_slot(GameUi *ui, bool saving);
void game_ui_finished(GameUi *ui, const char *message);
// True from an accepted command or slot choice until the interpreter needs the user again.
bool game_ui_awaiting_response(const GameUi *ui);
void game_ui_keyboard_action(GameUi *ui, GameKeyboardAction action, char character = 0);
void game_ui_ble_status(GameUi *ui, const char *status);
void game_ui_ble_passkey(GameUi *ui, bool visible, uint32_t passkey);
void game_ui_scroll(GameUi *ui, bool older);
const char *game_ui_text(GameUi *ui);
const char *game_ui_input(GameUi *ui);
void game_ui_slot_rect(GameUi *ui, unsigned slot, int *rect);
// Full-screen picture shown while the device sleeps; covers any dialog.
void game_ui_sleep_screen(GameUi *ui, bool visible);
