#ifdef STICKY_TOUCH_GAME

#include "game_runtime.h"

#include "ble_keymap.h"
#include "ble_keyboard.h"
#include "diagnostic_geometry.h"
#include "driver/gpio.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "freertos/timers.h"
#include "game_storage.h"
#include "game_ui.h"
#include "gt911.h"
#include "heap_diagnostics.h"
#include "mono_dirty.h"
#include "refresh_policy.h"
#include "rgb565_mono.h"
#include "sticky_bridge.h"
#include "touch_display_gate.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <memory>
#include <new>
#include <string>

int bocfel_main(int argc, char **argv);

namespace {
constexpr char tag[] = "sticky_game";
constexpr int width = 800, height = 480;
constexpr std::size_t mono_size = width * height / 8;
constexpr std::size_t render_size = width * height * sizeof(uint16_t);
constexpr gpio_num_t card_detect = GPIO_NUM_11;
constexpr gpio_num_t button_up = GPIO_NUM_5;
constexpr gpio_num_t button_down = GPIO_NUM_6;
constexpr gpio_num_t button_top = GPIO_NUM_4;
constexpr TickType_t sleep_press = pdMS_TO_TICKS(1500);
constexpr char game_dir[] = "/sdcard/games";

enum class EventType : uint8_t { Output, Input, Save, Restore, SaveResult, Finished };
struct Event { EventType type; char text[192]; };
enum class BleEventType : uint8_t { Key, Status, Connection, Passkey };
struct BleEvent {
    BleEventType type;
    kb_event_t key;
    bool connected;
    uint32_t passkey;
    char text[96];
};
struct Reply { unsigned choice; char text[80]; };
QueueHandle_t events;
QueueHandle_t replies;
QueueHandle_t ble_events;
SemaphoreHandle_t image_lock;
SemaphoreHandle_t refresh_signal;
TaskHandle_t refresh_task;
seeed_epaper_panel_handle_t panel;
GT911 *touch;
uint16_t *render_buffer;
uint8_t *pending_image, *refresh_image;
GameUi *ui;
StoryScan stories;
std::string selected_story;
std::unique_ptr<GameStorage> storage;
char output_buffer[192];
std::size_t output_length;
char input_buffer[80];
std::size_t input_length, input_position;
std::atomic<bool> card_lost{false};
std::atomic<bool> quit_requested{false};
std::atomic<uint32_t> pending_frame{0};
std::atomic<uint32_t> displayed_frame{0};
std::atomic<bool> panel_awake{false};
enum class RefreshPhase : uint8_t { Waiting, Standby, Preparing, Updating, Retrying };
std::atomic<RefreshPhase> refresh_phase{RefreshPhase::Waiting};
// Keeps the command echo off the slow panel until the response can be drawn with it.
std::atomic<bool> refresh_held{false};
TickType_t held_since;
constexpr TickType_t max_refresh_hold = pdMS_TO_TICKS(1500);

void hold_refresh()
{
    held_since = xTaskGetTickCount();
    refresh_held.store(true);
}
const char *refresh_phase_name(RefreshPhase phase)
{
    switch (phase) {
    case RefreshPhase::Waiting: return "waiting";
    case RefreshPhase::Standby: return "standby";
    case RefreshPhase::Preparing: return "preparing";
    case RefreshPhase::Updating: return "updating";
    case RefreshPhase::Retrying: return "retrying";
    }
    return "unknown";
}
bool touch_error_reported;
bool ble_ready;
BleKeyState ble_key_state;

void post(EventType type, const char *text = "")
{
    Event event = {};
    event.type = type;
    std::snprintf(event.text, sizeof(event.text), "%s", text);
    xQueueSend(events, &event, portMAX_DELAY);
}

void worker(void *)
{
    char program[] = "bocfel";
    char no_config[] = "-C";
    char undo_limit[] = "-u4";
    char *args[] = {program, no_config, undo_limit, &selected_story[0], nullptr};
    int result = bocfel_main(4, args);
    sticky_bocfel::flush();
    char message[100];
    std::snprintf(message, sizeof(message), "\n[Interpreter stopped: %d. Restart device.]\n", result);
    post(EventType::Finished, message);
    ESP_LOGI(tag, "Interpreter stopped (%d), stack remaining %u bytes",
             result, static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
    vTaskDelete(nullptr);
}

bool start_story(void *, unsigned index)
{
    if (index >= stories.names.size() || card_lost.load() || gpio_get_level(card_detect) != 0) return false;
    try {
        selected_story = std::string(game_dir) + "/" + stories.names[index];
        storage.reset(new GameStorage(selected_story));
    } catch (const std::bad_alloc &) {
        selected_story.clear();
        return false;
    }
    if (xTaskCreate(worker, "bocfel", 32768, nullptr, 1, nullptr) != pdPASS) {
        storage.reset();
        selected_story.clear();
        return false;
    }
    return true;
}

bool submit_command(void *, const char *command)
{
    Reply reply = {};
    std::snprintf(reply.text, sizeof(reply.text), "%s", command);
    if (xQueueSend(replies, &reply, 0) != pdTRUE) return false;
    if (std::strcmp(command, "/quit") == 0) quit_requested.store(true);
    hold_refresh();
    return true;
}

bool submit_slot(void *, unsigned choice)
{
    Reply reply = {};
    reply.choice = choice;
    if (xQueueSend(replies, &reply, 0) != pdTRUE) return false;
    hold_refresh();
    return true;
}

SlotState get_slot_state(void *, unsigned slot)
{
    if (!storage || card_lost.load() || gpio_get_level(card_detect) != 0) return SlotState::Error;
    return storage->slot_state(slot);
}

bool request_ble_scan(void *)
{
    if (!ble_ready) return false;
    ble_keyboard_enable();
    return true;
}

void on_ble_key(const kb_event_t *key)
{
    BleEvent event = {};
    event.type = BleEventType::Key;
    event.key = *key;
    if (xQueueSend(ble_events, &event, 0) != pdTRUE) {
        ESP_LOGW(tag, "Bluetooth key event queue full; key dropped");
    }
}

void on_ble_status(const char *status)
{
    BleEvent event = {};
    event.type = BleEventType::Status;
    std::snprintf(event.text, sizeof(event.text), "%s", status);
    if (xQueueSend(ble_events, &event, 0) != pdTRUE) {
        ESP_LOGW(tag, "Bluetooth status event queue full");
    }
}

void on_ble_connection(bool connected)
{
    BleEvent event = {};
    event.type = BleEventType::Connection;
    event.connected = connected;
    if (xQueueSend(ble_events, &event, 0) != pdTRUE) {
        ESP_LOGW(tag, "Bluetooth connection event queue full");
    }
}

void on_ble_passkey(uint32_t passkey)
{
    BleEvent event = {};
    event.type = BleEventType::Passkey;
    event.passkey = passkey;
    if (xQueueSend(ble_events, &event, 0) != pdTRUE) {
        ESP_LOGW(tag, "Bluetooth pairing event queue full");
    }
}

void process_ble_events()
{
    BleEvent event = {};
    while (xQueueReceive(ble_events, &event, 0) == pdTRUE) {
        if (event.type == BleEventType::Status) {
            game_ui_ble_status(ui, event.text);
            continue;
        }
        if (event.type == BleEventType::Connection) {
            if (event.connected) ble_keyboard_set_leds(ble_key_state.leds());
            continue;
        }
        if (event.type == BleEventType::Passkey) {
            game_ui_ble_passkey(ui, event.passkey != BLE_PASSKEY_DISMISS, event.passkey);
            continue;
        }
        const auto translated = translate_ble_key(event.key, ble_key_state);
        switch (translated.action) {
        case BleKeyAction::Character:
            game_ui_keyboard_action(ui, GameKeyboardAction::Character, translated.character);
            break;
        case BleKeyAction::Backspace:
            game_ui_keyboard_action(ui, GameKeyboardAction::Backspace);
            break;
        case BleKeyAction::Delete:
            game_ui_keyboard_action(ui, GameKeyboardAction::Delete);
            break;
        case BleKeyAction::Left:
            game_ui_keyboard_action(ui, GameKeyboardAction::Left);
            break;
        case BleKeyAction::Right:
            game_ui_keyboard_action(ui, GameKeyboardAction::Right);
            break;
        case BleKeyAction::Enter:
            game_ui_keyboard_action(ui, GameKeyboardAction::Enter);
            break;
        case BleKeyAction::LockChanged:
            ble_keyboard_set_leds(ble_key_state.leds());
            break;
        case BleKeyAction::None:
            break;
        }
    }
}

void init_ble_keyboard()
{
    const esp_err_t error = nvs_flash_init();
    if (error != ESP_OK) {
        ESP_LOGE(tag, "Bluetooth bond storage unavailable: %s", esp_err_to_name(error));
        return;
    }
    ble_events = xQueueCreate(16, sizeof(BleEvent));
    if (!ble_events) {
        ESP_LOGE(tag, "Cannot create Bluetooth input queue");
        return;
    }
    ble_keyboard_set_callback(on_ble_key);
    ble_keyboard_set_status_text_callback(on_ble_status);
    ble_keyboard_set_connect_callback(on_ble_connection);
    ble_keyboard_set_passkey_callback(on_ble_passkey);
    ble_keyboard_init_idle();
    ble_ready = true;
}

uint32_t tick_ms() { return static_cast<uint32_t>(esp_timer_get_time() / 1000); }

void flush_display(lv_display_t *display, const lv_area_t *, uint8_t *pixels)
{
    xSemaphoreTake(image_lock, portMAX_DELAY);
    rgb565_to_panel_mono(reinterpret_cast<const uint16_t *>(pixels),
                         pending_image, width, height);
    ++pending_frame;
    xSemaphoreGive(image_lock);
    xSemaphoreGive(refresh_signal);
    lv_display_flush_ready(display);
}

void read_touch(lv_indev_t *, lv_indev_data_t *data)
{
    static TouchDisplayGate gate;
    static bool touching = false;
    GTPoint points[GT911::kMaxTouchPoints] = {};
    const int count = touch->read_points(points);
    if (count < 0 && !touch_error_reported) {
        ESP_LOGE(tag, "Touch read failed");
        touch_error_reported = true;
    } else if (count >= 0) {
        touch_error_reported = false;
    }
    const bool display_current = !refresh_held.load() &&
                                 pending_frame.load() == displayed_frame.load();
    const bool accepted = gate.update(count > 0, display_current);
    if (count > 0 && !touching && !accepted && !display_current) {
        ESP_LOGI(tag, "Touch ignored while display update pending");
    }
    touching = count > 0;
    if (accepted) {
        const TouchPosition position = touch_to_screen(points[0].x, points[0].y);
        data->point.x = position.x;
        data->point.y = position.y;
        data->state = LV_INDEV_STATE_PRESSED;
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
}

void refresh_worker(void *)
{
    RefreshPolicy policy;
    bool awake = false;
    while (true) {
        refresh_phase.store(RefreshPhase::Waiting);
        const bool signaled = xSemaphoreTake(refresh_signal, pdMS_TO_TICKS(2000)) == pdTRUE;
        if (!signaled && pending_frame.load() == displayed_frame.load()) {
            if (awake) {
                refresh_phase.store(RefreshPhase::Standby);
                esp_err_t error = seeed_epaper_panel_standby(panel);
                if (error != ESP_OK) {
                    ESP_LOGE(tag, "Display standby failed: %s", esp_err_to_name(error));
                    policy.failed();
                    xSemaphoreGive(refresh_signal);
                } else {
                    awake = false;
                    panel_awake.store(false);
                }
            }
            continue;
        }
        if (!signaled) ESP_LOGW(tag, "Display wakeup missed; retrying pending frame");
        refresh_phase.store(RefreshPhase::Preparing);
        vTaskDelay(pdMS_TO_TICKS(30));
        while (refresh_held.load()) vTaskDelay(pdMS_TO_TICKS(10));
        xSemaphoreTake(image_lock, portMAX_DELAY);
        const uint32_t revision = pending_frame.load();
        MonoDirtyArea dirty = {};
        const bool changed = !policy.has_frame() ||
                             mono_dirty_area(refresh_image, pending_image, width, height, dirty);
        if (!changed) {
            displayed_frame.store(revision);
            xSemaphoreGive(image_lock);
            continue;
        }
        const auto mode = policy.full_required()
                              ? SEEED_EPAPER_REFRESH_FULL : SEEED_EPAPER_REFRESH_PARTIAL;
        if (mode == SEEED_EPAPER_REFRESH_FULL) dirty = {0, 0, width, height};
        std::memcpy(refresh_image, pending_image, mono_size);
        xSemaphoreGive(image_lock);
        const seeed_epaper_area_t area = {static_cast<uint16_t>(dirty.x),
                                         static_cast<uint16_t>(dirty.y),
                                         static_cast<uint16_t>(dirty.width),
                                         static_cast<uint16_t>(dirty.height)};
        const uint8_t *pixels = refresh_image + dirty.y * (width / 8) + dirty.x / 8;
        const int64_t started = esp_timer_get_time();
        refresh_phase.store(RefreshPhase::Updating);
        esp_err_t error = seeed_epaper_panel_refresh_area(
            panel, &area, pixels, width / 8, SEEED_EPAPER_PIXEL_FORMAT_MONO1_MSB, mode);
        if (error == ESP_OK) {
            ESP_LOGI(tag, "Display %s %ux%u in %lld ms",
                     mode == SEEED_EPAPER_REFRESH_FULL ? "full" : "partial",
                     static_cast<unsigned>(area.width), static_cast<unsigned>(area.height),
                     static_cast<long long>((esp_timer_get_time() - started) / 1000));
            awake = true;
            panel_awake.store(true);
            policy.completed(mode == SEEED_EPAPER_REFRESH_FULL);
            displayed_frame.store(revision);
        } else {
            policy.failed();
            ESP_LOGE(tag, "Display refresh failed: %s", esp_err_to_name(error));
            refresh_phase.store(RefreshPhase::Retrying);
            vTaskDelay(pdMS_TO_TICKS(500));
            xSemaphoreGive(refresh_signal);
        }
    }
}

void process_events()
{
    Event event = {};
    // Keep touch and rendering responsive even during a long burst.
    for (unsigned i = 0; i < 12 && xQueueReceive(events, &event, 0) == pdTRUE; ++i) {
        switch (event.type) {
        case EventType::Output: game_ui_output(ui, event.text); break;
        case EventType::Input: game_ui_waiting(ui); break;
        case EventType::Save: game_ui_choose_slot(ui, true); break;
        case EventType::Restore: game_ui_choose_slot(ui, false); break;
        case EventType::SaveResult: game_ui_save_result(ui, event.text[0] == '1'); break;
        case EventType::Finished:
            if (quit_requested.load()) esp_restart();
            game_ui_finished(ui, event.text);
            break;
        }
    }
}

void poll_button(gpio_num_t pin, unsigned &held, bool older)
{
    if (gpio_get_level(pin) == 0) {
        if (held < 3 && ++held == 3) game_ui_scroll(ui, older);
    } else {
        held = 0;
    }
}

// Outputs that must keep their level, or power and panel state are lost.
constexpr gpio_num_t sleep_held_pins[] = {
    GPIO_NUM_45, GPIO_NUM_46, // power latch
    GPIO_NUM_47, GPIO_NUM_42, GPIO_NUM_10, // display, touch and SD power
    GPIO_NUM_8, GPIO_NUM_15, GPIO_NUM_16, GPIO_NUM_17}; // SD CS, panel CS/DC/reset

void wait_for_release(gpio_num_t pin)
{
    unsigned released = 0;
    while (released < 3) {
        released = gpio_get_level(pin) ? released + 1 : 0;
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

bool wait_for_display()
{
    const TickType_t started = xTaskGetTickCount();
    while ((pending_frame.load() != displayed_frame.load() || panel_awake.load() ||
            refresh_phase.load() != RefreshPhase::Waiting) &&
           xTaskGetTickCount() - started < pdMS_TO_TICKS(15000)) {
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    return pending_frame.load() == displayed_frame.load() && !panel_awake.load() &&
           refresh_phase.load() == RefreshPhase::Waiting;
}

void sleep_until_button(lv_display_t *display)
{
    if (pending_frame.load() != displayed_frame.load()) {
        ESP_LOGW(tag, "Sleep postponed: display update pending");
        return;
    }
    bool ble_was_running = false;
    if (ble_ready && ble_keyboard_suspend(&ble_was_running) != ESP_OK) {
        ESP_LOGW(tag, "Sleep postponed: Bluetooth busy");
        game_ui_ble_status(ui, "Bluetooth busy;\nhold to sleep again");
        return;
    }
    game_ui_sleep_screen(ui, true);
    lv_refr_now(display);
    if (!wait_for_display()) {
        ESP_LOGE(tag, "Sleep postponed: display did not reach standby");
        game_ui_sleep_screen(ui, false);
        lv_refr_now(display);
        if (ble_events) xQueueReset(ble_events);
        ble_key_state = {};
        if (ble_was_running) ble_keyboard_enable();
        return;
    }
    wait_for_release(button_top);

    for (const auto pin : sleep_held_pins) gpio_hold_en(pin);
    // Keep the pull-up of the wake button instead of the sleep isolation.
    gpio_sleep_sel_dis(button_top);
    gpio_wakeup_enable(button_top, GPIO_INTR_LOW_LEVEL);
    esp_sleep_enable_gpio_wakeup();
    ESP_LOGI(tag, "Entering light sleep");
    const esp_err_t error = esp_light_sleep_start();
    gpio_wakeup_disable(button_top);
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_GPIO);
    for (const auto pin : sleep_held_pins) gpio_hold_dis(pin);
    if (error == ESP_OK) ESP_LOGI(tag, "Woke from light sleep");
    else ESP_LOGE(tag, "Light sleep failed: %s", esp_err_to_name(error));

    wait_for_release(button_top);
    game_ui_sleep_screen(ui, false);
    lv_refr_now(display);
    if (ble_events) xQueueReset(ble_events);
    ble_key_state = {};
    if (ble_was_running) ble_keyboard_enable();
}
}

namespace sticky_bocfel {
void yield() { vTaskDelay(1); }

std::size_t write(const void *buffer, std::size_t length)
{
    const char *bytes = static_cast<const char *>(buffer);
    for (std::size_t i = 0; i < length; ++i) {
        output_buffer[output_length++] = bytes[i];
        if (output_length == sizeof(output_buffer) - 1 || bytes[i] == '\n') flush();
    }
    return length;
}

void flush()
{
    if (!output_length) return;
    output_buffer[output_length] = '\0';
    post(EventType::Output, output_buffer);
    output_length = 0;
}

std::size_t read(void *buffer, std::size_t length)
{
    if (input_position == input_length) {
        flush();
        post(EventType::Input);
        Reply reply = {};
        xQueueReceive(replies, &reply, portMAX_DELAY);
        std::snprintf(input_buffer, sizeof(input_buffer), "%.78s\n", reply.text);
        input_length = std::strlen(input_buffer);
        input_position = 0;
    }
    const auto count = std::min(length, input_length - input_position);
    std::memcpy(buffer, input_buffer + input_position, count);
    input_position += count;
    return count;
}

bool choose_file(FilePurpose purpose, FileMode mode, std::string &path)
{
    if (purpose != FilePurpose::Save || (mode != FileMode::Write && mode != FileMode::Read)) {
        post(EventType::Output, "\n[Only game save/restore is supported.]\n");
        return false;
    }
    flush();
    post(mode == FileMode::Write ? EventType::Save : EventType::Restore);
    Reply reply = {};
    xQueueReceive(replies, &reply, portMAX_DELAY);
    if (!reply.choice) return false;
    std::string error;
    bool ok = false;
    if (gpio_get_level(card_detect) != 0) card_lost.store(true);
    if (card_lost.load()) {
        error = "Card removed; restart after reinserting.";
    } else if (mode == FileMode::Write) {
        ok = storage->prepare_save(reply.choice & 0xffU, path, error, (reply.choice & 0x100U) != 0);
    } else {
        ok = storage->restore_path(reply.choice, path, error);
    }
    if (!ok || !error.empty()) {
        const std::string message = "\n[" + error + "]\n";
        post(EventType::Output, message.c_str());
    }
    return ok;
}

bool finish_save(bool success)
{
    std::string error;
    if (gpio_get_level(card_detect) != 0) card_lost.store(true);
    const bool ok = storage->finish_save(success, error, !card_lost.load());
    post(EventType::SaveResult, ok && error.empty() ? "1" : "0");
    if (!ok || !error.empty()) {
        const std::string message = "\n[" + error + "]\n";
        post(EventType::Output, message.c_str());
    }
    return ok;
}
}

esp_err_t run_touch_game(seeed_epaper_panel_handle_t display_panel, GT911 &touch_controller, bool card_ready)
{
    panel = display_panel;
    touch = &touch_controller;
    if (!check_game_heap("before story scan")) return ESP_FAIL;
    stories = card_ready ? scan_stories(game_dir) : StoryScan{{}, "No FAT card. Insert card and restart."};
    if (!check_game_heap("after story scan")) return ESP_FAIL;
    render_buffer = static_cast<uint16_t *>(heap_caps_malloc(render_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    pending_image = static_cast<uint8_t *>(heap_caps_malloc(mono_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    refresh_image = static_cast<uint8_t *>(heap_caps_malloc(mono_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    image_lock = xSemaphoreCreateMutex();
    refresh_signal = xSemaphoreCreateBinary();
    events = xQueueCreate(12, sizeof(Event));
    replies = xQueueCreate(2, sizeof(Reply));
    if (!render_buffer || !pending_image || !refresh_image || !image_lock || !refresh_signal || !events || !replies) {
        ESP_LOGE(tag, "Insufficient memory for display or queues");
        return ESP_ERR_NO_MEM;
    }
    if (!check_game_heap("after frame buffers and queues")) return ESP_FAIL;
    gpio_config_t keys = {};
    keys.pin_bit_mask = (1ULL << button_up) | (1ULL << button_down) | (1ULL << button_top);
    keys.mode = GPIO_MODE_INPUT;
    keys.pull_up_en = GPIO_PULLUP_ENABLE;
    if (gpio_config(&keys) != ESP_OK) ESP_LOGE(tag, "Page button setup failed");
    if (xTaskCreate(refresh_worker, "epaper_refresh", 6144, nullptr, 4, &refresh_task) != pdPASS)
        return ESP_ERR_NO_MEM;
    if (!check_game_heap("after refresh task")) return ESP_FAIL;
    lv_init();
    if (!check_game_heap("after lv_init")) return ESP_FAIL;
    lv_tick_set_cb(tick_ms);
    ESP_LOGI(tag, "Creating LVGL display");
    lv_display_t *display = lv_display_create(width, height);
    if (!display) return ESP_ERR_NO_MEM;
    if (!check_game_heap("after LVGL display creation")) return ESP_FAIL;
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, render_buffer, nullptr, render_size, LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(display, flush_display);
    lv_indev_t *input = lv_indev_create();
    if (!input) return ESP_ERR_NO_MEM;
    lv_indev_set_type(input, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(input, read_touch);
    if (!check_game_heap("after LVGL input creation")) return ESP_FAIL;
    init_ble_keyboard();
    if (!check_game_heap("after BLE idle initialization")) return ESP_FAIL;
    try {
        ui = game_ui_create(stories,
                            {start_story, submit_command, submit_slot, request_ble_scan, get_slot_state}, nullptr);
    } catch (const std::bad_alloc &) {
        ESP_LOGE(tag, "Insufficient memory for the game UI");
        return ESP_ERR_NO_MEM;
    }
    if (!check_game_heap("after game UI creation")) return ESP_FAIL;
    ESP_LOGI(tag, "UI ready; internal free %u, PSRAM free %u",
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)));
    unsigned up = 0, down = 0;
    TickType_t top_since = 0;
    bool sleep_requested = false;
    bool removed_reported = false;
    TickType_t last_report = xTaskGetTickCount();
    TickType_t pending_since = 0;
    bool pending_warning = false;
    while (true) {
        process_events();
        if (ble_events) process_ble_events();
        poll_button(button_up, up, true);
        poll_button(button_down, down, false);
        if (gpio_get_level(button_top) != 0) {
            top_since = 0;
            sleep_requested = false;
        } else if (!top_since) {
            top_since = xTaskGetTickCount();
        } else if (!sleep_requested && xTaskGetTickCount() - top_since >= sleep_press &&
                   !refresh_held.load() && !game_ui_awaiting_response(ui)) {
            sleep_requested = true;
            sleep_until_button(display);
        }
        if (card_ready && gpio_get_level(card_detect) != 0 && !removed_reported) {
            card_lost.store(true);
            ESP_LOGE(tag, "SD card removed; restart after reinserting");
            if (!selected_story.empty()) game_ui_output(ui, "\n[Card removed; restart after reinserting.]\n");
            removed_reported = true;
        }
        lv_timer_handler();
        if (refresh_held.load() && (!game_ui_awaiting_response(ui) ||
                                    xTaskGetTickCount() - held_since >= max_refresh_hold)) {
            lv_refr_now(display);
            refresh_held.store(false);
        }
        const TickType_t now = xTaskGetTickCount();
        if (pending_frame.load() == displayed_frame.load()) {
            pending_since = 0;
            pending_warning = false;
        } else if (!pending_since) {
            pending_since = now;
        } else if (!pending_warning && now - pending_since >= pdMS_TO_TICKS(12000)) {
            ESP_LOGE(tag, "Display pending for 12s: phase=%s pending=%lu displayed=%lu worker stack free=%u",
                     refresh_phase_name(refresh_phase.load()),
                     static_cast<unsigned long>(pending_frame.load()),
                     static_cast<unsigned long>(displayed_frame.load()),
                     static_cast<unsigned>(uxTaskGetStackHighWaterMark(refresh_task)));
            ESP_LOGE(tag, "Display diagnosis: stage=%d (1=bitmap 2=commit) spi=%d busy_wait=%d busy_pin=%d last_command=0x%02x",
                     seeed_epaper_panel_refresh_stage(),
                     seeed_epaper_panel_spi_transfer_active(),
                     seeed_epaper_panel_busy_wait_active(), gpio_get_level(GPIO_NUM_18),
                     static_cast<unsigned>(seeed_epaper_panel_last_command()));
            pending_warning = true;
        }
        if (now - last_report >= pdMS_TO_TICKS(60000)) {
            last_report = now;
            ESP_LOGI(tag, "UI stack free %u, timer stack free %u, internal free %u, largest internal %u, PSRAM free %u",
                     static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)),
                     static_cast<unsigned>(uxTaskGetStackHighWaterMark(xTimerGetTimerDaemonTaskHandle())),
                     static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
                     static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
                     static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)));
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
#endif
