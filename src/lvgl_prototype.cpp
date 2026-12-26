#ifdef STICKY_LVGL_PROTOTYPE

#include "lvgl_prototype.h"

#include <cstring>

#include "diagnostic_geometry.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "gt911.h"
#include "lvgl.h"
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
lv_obj_t *keyboard;
lv_obj_t *toggle_label;
bool touch_error_reported;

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
    const seeed_epaper_area_t area = {0, 0, width, height};
    while (true) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        vTaskDelay(pdMS_TO_TICKS(150));
        xSemaphoreTake(image_lock, portMAX_DELAY);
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
            ++updates;
            ESP_LOGI(tag, "Refresh %u: %s", updates,
                     mode == SEEED_EPAPER_REFRESH_FULL ? "full" : "partial");
        } else {
            updates = 0;
            ESP_LOGE(tag, "Display refresh failed: %s", esp_err_to_name(error));
        }
    }
}

void toggle_keyboard(lv_event_t *)
{
    if (lv_obj_has_flag(keyboard, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_remove_flag(keyboard, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(toggle_label, "HIDE");
    } else {
        lv_obj_add_flag(keyboard, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(toggle_label, "KEYBOARD");
    }
}

void create_ui()
{
    lv_obj_t *screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, lv_color_white(), 0);
    lv_obj_set_style_text_color(screen, lv_color_black(), 0);

    lv_obj_t *title = lv_label_create(screen);
    lv_label_set_text(title, "STICKY KEYBOARD TEST");
    lv_obj_set_pos(title, 20, 12);

    lv_obj_t *intro = lv_label_create(screen);
    lv_label_set_text(intro, "Touch the text to move the cursor.");
    lv_obj_set_pos(intro, 20, 46);

    lv_obj_t *input = lv_textarea_create(screen);
    lv_obj_set_pos(input, 15, 80);
    lv_obj_set_size(input, 590, 52);
    lv_textarea_set_one_line(input, true);
    lv_textarea_set_max_length(input, 78);
    lv_textarea_set_text(input, "open chest");
    lv_textarea_set_cursor_click_pos(input, true);
    lv_obj_set_style_anim_duration(input, 0, LV_PART_CURSOR);

    keyboard = lv_keyboard_create(screen);
    lv_obj_set_pos(keyboard, 10, 170);
    lv_obj_set_size(keyboard, 600, 290);
    lv_keyboard_set_textarea(keyboard, input);

    lv_obj_t *toggle = lv_button_create(screen);
    lv_obj_set_pos(toggle, 630, 400);
    lv_obj_set_size(toggle, 150, 55);
    lv_obj_add_event_cb(toggle, toggle_keyboard, LV_EVENT_CLICKED, nullptr);
    toggle_label = lv_label_create(toggle);
    lv_label_set_text(toggle_label, "HIDE");
    lv_obj_center(toggle_label);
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
    create_ui();
    ESP_LOGI(tag, "LVGL keyboard test ready");
    while (true) {
        lv_timer_handler();
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

#endif
