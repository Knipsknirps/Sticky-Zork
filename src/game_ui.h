#pragma once

#include "game_storage.h"
#include "lvgl.h"

struct GameUi;
struct GameUiCallbacks {
    bool (*start)(void *, unsigned);
    bool (*submit)(void *, const char *);
    bool (*slot)(void *, unsigned);
};

GameUi *game_ui_create(const StoryScan &stories, GameUiCallbacks callbacks, void *context);
void game_ui_output(GameUi *ui, const char *text);
void game_ui_waiting(GameUi *ui);
void game_ui_choose_slot(GameUi *ui, bool saving);
void game_ui_finished(GameUi *ui, const char *message);
void game_ui_scroll(GameUi *ui, bool older);
const char *game_ui_text(GameUi *ui);
const char *game_ui_input(GameUi *ui);
void game_ui_slot_rect(GameUi *ui, unsigned slot, int *rect);
