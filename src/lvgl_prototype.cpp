#ifdef STICKY_LVGL_PROTOTYPE

#include "lvgl_prototype.h"

#include <cstdio>
#include <cstring>

#include "diagnostic_geometry.h"
#include "ble_keymap.h"
#include "ble_layout.h"
#include "ble_keyboard.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "gt911.h"
#include "keyboard_ui.h"
#include "lvgl.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "rgb565_mono.h"

namespace {
constexpr char tag[] = "sticky_lvgl";
constexpr int width = 800;
constexpr int height = 480;
constexpr size_t mono_size = width * height / 8;
constexpr size_t render_size = width * height * sizeof(uint16_t);

seeed_epaper_panel_handle_t display_panel;
GT911 *touch_controller;
uint16_t *render_buffer;
uint8_t *pending_image;
uint8_t *refresh_image;
SemaphoreHandle_t image_lock;
TaskHandle_t refresh_task;
bool touch_error_reported;
KeyboardUi *keyboard_ui;
QueueHandle_t ble_event_queue;
bool ble_passkey_visible;
BleKeyState ble_key_state;
BleLayout ble_layout = BleLayout::Unknown;
bool ble_layout_saved;
bool ble_connected;
uint8_t ble_address[6];

enum class BleUiEventType : uint8_t { Key, Status, Connection, Passkey, Country };
struct BleUiEvent {
    BleUiEventType type;
    kb_event_t key;
    bool connected;
    uint32_t passkey;
    uint8_t country;
    uint8_t address[6];
    bool has_address;
    char status[96];
};

void enqueue_ble_event(const BleUiEvent &event)
{
    if (xQueueSend(ble_event_queue, &event, 0) != pdTRUE) {
        ESP_LOGE(tag, "Bluetooth UI event queue full; input event dropped");
    }
}

void on_ble_key(const kb_event_t *key)
{
    BleUiEvent event = {};
    event.type = BleUiEventType::Key;
    event.key = *key;
    enqueue_ble_event(event);
}

void on_ble_status(const char *status)
{
    BleUiEvent event = {};
    event.type = BleUiEventType::Status;
    std::snprintf(event.status, sizeof(event.status), "%s", status);
    enqueue_ble_event(event);
}

void on_ble_connection(bool connected)
{
    BleUiEvent event = {};
    event.type = BleUiEventType::Connection;
    event.connected = connected;
    if (connected) event.has_address = ble_keyboard_get_device_addr(event.address);
    enqueue_ble_event(event);
}

void on_ble_country(const uint8_t address[6], uint8_t country)
{
    BleUiEvent event = {};
    event.type = BleUiEventType::Country;
    std::memcpy(event.address, address, sizeof(event.address));
    event.country = country;
    enqueue_ble_event(event);
}

void layout_key(char (&key)[13], const uint8_t address[6])
{
    std::snprintf(key, sizeof(key), "%02X%02X%02X%02X%02X%02X",
                  unsigned(address[0]), unsigned(address[1]), unsigned(address[2]),
                  unsigned(address[3]), unsigned(address[4]), unsigned(address[5]));
}

void set_layout(BleLayout layout, const char *label)
{
    ble_layout = layout;
    ble_key_state.german = layout == BleLayout::German;
    ble_key_state.dead_key = 0;
    lv_label_set_text(keyboard_ui->layout_status, label);
}

void select_layout(lv_event_t *event)
{
    if (!ble_connected) return;
    const BleLayout chosen = lv_event_get_current_target_obj(event) == keyboard_ui->layout_de ?
                             BleLayout::German : BleLayout::Us;
    char key[13];
    layout_key(key, ble_address);
    nvs_handle_t handle;
    esp_err_t error = nvs_open("kb_layout", NVS_READWRITE, &handle);
    if (error == ESP_OK) {
        error = nvs_set_u8(handle, key, static_cast<uint8_t>(chosen));
        if (error == ESP_OK) error = nvs_commit(handle);
        nvs_close(handle);
    }
    ble_layout_saved = true;
    if (error != ESP_OK) {
        ESP_LOGE(tag, "Cannot store keyboard layout: %s", esp_err_to_name(error));
        set_layout(chosen, chosen == BleLayout::German ? "DE (not saved)" : "US (not saved)");
    } else {
        set_layout(chosen, chosen == BleLayout::German ? "DE (saved)" : "US (saved)");
    }
}

void layout_connection(const BleUiEvent &event)
{
    ble_connected = event.connected && event.has_address;
    ble_layout_saved = false;
    ble_layout = BleLayout::Unknown;
    ble_key_state.dead_key = 0;
    if (!ble_connected) {
        lv_obj_add_flag(keyboard_ui->layout_status, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(keyboard_ui->layout_de, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(keyboard_ui->layout_us, LV_OBJ_FLAG_HIDDEN);
        if (event.connected) ESP_LOGE(tag, "Bluetooth keyboard address unavailable");
        return;
    }
    std::memcpy(ble_address, event.address, sizeof(ble_address));
    lv_obj_remove_flag(keyboard_ui->layout_status, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(keyboard_ui->layout_de, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(keyboard_ui->layout_us, LV_OBJ_FLAG_HIDDEN);
    set_layout(BleLayout::Unknown, "Detecting...");
    char key[13];
    layout_key(key, ble_address);
    nvs_handle_t handle;
    esp_err_t error = nvs_open("kb_layout", NVS_READONLY, &handle);
    uint8_t value = 0;
    if (error == ESP_OK) {
        error = nvs_get_u8(handle, key, &value);
        nvs_close(handle);
    }
    if (error == ESP_OK) {
        const BleLayout stored = ble_layout_from_saved(value);
        if (stored != BleLayout::Unknown) {
            ble_layout_saved = true;
            set_layout(stored, stored == BleLayout::German ? "DE (saved)" : "US (saved)");
        } else {
            ESP_LOGE(tag, "Stored keyboard layout is invalid: %u", unsigned(value));
            lv_label_set_text(keyboard_ui->layout_status, "Invalid setting;\nchoose layout");
        }
    } else if (error != ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGE(tag, "Cannot read keyboard layout: %s", esp_err_to_name(error));
        lv_label_set_text(keyboard_ui->layout_status, "Storage error;\nchoose layout");
    }
}

void on_ble_passkey(uint32_t passkey)
{
    BleUiEvent event = {};
    event.type = BleUiEventType::Passkey;
    event.passkey = passkey;
    enqueue_ble_event(event);
}

void request_ble_scan(lv_event_t *)
{
    ESP_LOGI(tag, "Bluetooth keyboard scan requested");
    ble_keyboard_enable();
}

void apply_ble_key(const kb_event_t &key)
{
    if (ble_layout == BleLayout::Unknown) return;
    const BleKeyTranslation translated = translate_ble_key(key, ble_key_state);
    switch (translated.action) {
    case BleKeyAction::Character:
        {
            const uint32_t characters[] = {translated.character, translated.second};
            for (const uint32_t c : characters) {
                if (!c) continue;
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
                lv_textarea_add_text(keyboard_ui->input, text);
            }
        }
        break;
    case BleKeyAction::Backspace:
        lv_textarea_delete_char(keyboard_ui->input);
        break;
    case BleKeyAction::Enter:
        lv_obj_send_event(keyboard_ui->input, LV_EVENT_READY, nullptr);
        break;
    case BleKeyAction::Left:
        lv_textarea_cursor_left(keyboard_ui->input);
        break;
    case BleKeyAction::Right:
        lv_textarea_cursor_right(keyboard_ui->input);
        break;
    case BleKeyAction::Delete:
        lv_textarea_delete_char_forward(keyboard_ui->input);
        break;
    case BleKeyAction::LockChanged:
        ble_keyboard_set_leds(ble_key_state.leds());
        break;
    case BleKeyAction::None:
    case BleKeyAction::DeadKey:
        break;
    }
}

void process_ble_events()
{
    if (!ble_event_queue) {
        return;
    }
    BleUiEvent event = {};
    while (xQueueReceive(ble_event_queue, &event, 0) == pdTRUE) {
        switch (event.type) {
        case BleUiEventType::Key:
            apply_ble_key(event.key);
            break;
        case BleUiEventType::Status:
            if (!ble_passkey_visible) {
                lv_label_set_text(keyboard_ui->bluetooth_status, event.status);
            }
            break;
        case BleUiEventType::Connection:
            layout_connection(event);
            if (event.connected) {
                ble_keyboard_set_leds(ble_key_state.leds());
            }
            if (!ble_passkey_visible) {
                lv_label_set_text(keyboard_ui->bluetooth_status,
                                  event.connected ? "Keyboard connected" : "Keyboard disconnected");
            }
            break;
        case BleUiEventType::Country:
            if (ble_connected && !ble_layout_saved &&
                std::memcmp(event.address, ble_address, sizeof(ble_address)) == 0) {
                const BleLayout detected = ble_layout_from_country(event.country);
                if (detected == BleLayout::Unknown) {
                    if (event.country == 0) {
                        set_layout(detected, "Choose layout");
                    } else {
                        set_layout(detected, "Unsupported;\nchoose layout");
                    }
                } else {
                    set_layout(detected, detected == BleLayout::German ? "DE (detected)" : "US (detected)");
                }
            }
            break;
        case BleUiEventType::Passkey:
            if (event.passkey == BLE_PASSKEY_DISMISS) {
                ble_passkey_visible = false;
                lv_label_set_text(keyboard_ui->bluetooth_status, "Pairing ended");
            } else {
                ble_passkey_visible = true;
                lv_label_set_text_fmt(keyboard_ui->bluetooth_status,
                                      "Pair code:\n%06lu\nType + Enter",
                                      static_cast<unsigned long>(event.passkey));
            }
            break;
        }
    }
}

void init_ble_keyboard()
{
    esp_err_t error = nvs_flash_init();
    if (error != ESP_OK) {
        ESP_LOGE(tag, "Bluetooth bond storage unavailable: %s", esp_err_to_name(error));
        lv_label_set_text(keyboard_ui->bluetooth_status, "Bluetooth storage unavailable");
        lv_obj_add_state(keyboard_ui->bluetooth_scan, LV_STATE_DISABLED);
        return;
    }
    ble_event_queue = xQueueCreate(32, sizeof(BleUiEvent));
    if (!ble_event_queue) {
        ESP_LOGE(tag, "Cannot create Bluetooth event queue");
        lv_label_set_text(keyboard_ui->bluetooth_status, "Bluetooth input unavailable");
        lv_obj_add_state(keyboard_ui->bluetooth_scan, LV_STATE_DISABLED);
        return;
    }
    ble_keyboard_set_callback(on_ble_key);
    ble_keyboard_set_status_text_callback(on_ble_status);
    ble_keyboard_set_connect_callback(on_ble_connection);
    ble_keyboard_set_country_callback(on_ble_country);
    ble_keyboard_set_passkey_callback(on_ble_passkey);
    ble_keyboard_init_idle();
}

uint32_t tick_ms()
{
    return static_cast<uint32_t>(esp_timer_get_time() / 1000);
}

void flush(lv_display_t *display, const lv_area_t *, uint8_t *pixels)
{
    xSemaphoreTake(image_lock, portMAX_DELAY);
    rgb565_to_panel_mono(reinterpret_cast<const uint16_t *>(pixels),
                         pending_image, width, height);
    xSemaphoreGive(image_lock);
    xTaskNotifyGive(refresh_task);
    lv_display_flush_ready(display);
}

void read_touch(lv_indev_t *, lv_indev_data_t *data)
{
    GTPoint points[GT911::kMaxTouchPoints] = {};
    const int count = touch_controller->read_points(points);
    if (count < 0 && !touch_error_reported) {
        ESP_LOGE(tag, "Touch read failed");
        touch_error_reported = true;
    } else if (count >= 0) {
        touch_error_reported = false;
    }
    if (count > 0) {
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
    unsigned updates = 0;
    bool have_frame = false;
    const seeed_epaper_area_t area = {0, 0, width, height};
    while (true) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        vTaskDelay(pdMS_TO_TICKS(150));
        xSemaphoreTake(image_lock, portMAX_DELAY);
        if (have_frame && std::memcmp(refresh_image, pending_image, mono_size) == 0) {
            xSemaphoreGive(image_lock);
            continue;
        }
        std::memcpy(refresh_image, pending_image, mono_size);
        xSemaphoreGive(image_lock);
        const auto mode = updates % 12 == 0 ? SEEED_EPAPER_REFRESH_FULL
                                            : SEEED_EPAPER_REFRESH_PARTIAL;
        esp_err_t error = seeed_epaper_panel_refresh_area(
            display_panel, &area, refresh_image, width / 8,
            SEEED_EPAPER_PIXEL_FORMAT_MONO1_MSB, mode);
        if (error == ESP_OK) {
            error = seeed_epaper_panel_standby(display_panel);
        }
        if (error == ESP_OK) {
            have_frame = true;
            ++updates;
            ESP_LOGI(tag, "Refresh %u: %s", updates,
                     mode == SEEED_EPAPER_REFRESH_FULL ? "full" : "partial");
        } else {
            have_frame = false;
            updates = 0;
            ESP_LOGE(tag, "Display refresh failed: %s", esp_err_to_name(error));
        }
    }
}

} // namespace

esp_err_t run_lvgl_prototype(seeed_epaper_panel_handle_t panel, GT911 &touch)
{
    display_panel = panel;
    touch_controller = &touch;
    render_buffer = static_cast<uint16_t *>(
        heap_caps_malloc(render_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    pending_image = static_cast<uint8_t *>(
        heap_caps_malloc(mono_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    refresh_image = static_cast<uint8_t *>(
        heap_caps_malloc(mono_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    image_lock = xSemaphoreCreateMutex();
    if (!render_buffer || !pending_image || !refresh_image || !image_lock) {
        ESP_LOGE(tag, "Cannot allocate LVGL frame buffers or mutex");
        return ESP_ERR_NO_MEM;
    }
    if (xTaskCreate(refresh_worker, "epaper_refresh", 6144, nullptr, 4,
                    &refresh_task) != pdPASS) {
        ESP_LOGE(tag, "Cannot start display refresh task");
        return ESP_ERR_NO_MEM;
    }

    lv_init();
    lv_tick_set_cb(tick_ms);
    lv_display_t *display = lv_display_create(width, height);
    if (!display) {
        ESP_LOGE(tag, "Cannot create LVGL display");
        return ESP_ERR_NO_MEM;
    }
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, render_buffer, nullptr, render_size,
                           LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(display, flush);
    lv_indev_t *input = lv_indev_create();
    if (!input) {
        ESP_LOGE(tag, "Cannot create LVGL touch input");
        return ESP_ERR_NO_MEM;
    }
    lv_indev_set_type(input, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(input, read_touch);
    keyboard_ui = create_keyboard_ui();
    init_ble_keyboard();
    lv_obj_add_event_cb(keyboard_ui->bluetooth_scan, request_ble_scan,
                        LV_EVENT_CLICKED, nullptr);
    lv_obj_add_event_cb(keyboard_ui->layout_de, select_layout, LV_EVENT_CLICKED, nullptr);
    lv_obj_add_event_cb(keyboard_ui->layout_us, select_layout, LV_EVENT_CLICKED, nullptr);
    ESP_LOGI(tag, "LVGL keyboard test ready");
    while (true) {
        process_ble_events();
        lv_timer_handler();
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

#endif
