#include "hardware_test.h"

#include <cstdio>
#include <cstring>

#include "canvas.h"
#include "diagnostic_geometry.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/sdspi_host.h"
#include "driver/spi_master.h"
#ifdef STICKY_SERIAL_INTERPRETER
#include "driver/uart.h"
#include "driver/uart_vfs.h"
#endif
#include "epaper_panel.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_vfs_fat.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "gt911.h"
#ifdef STICKY_LVGL_PROTOTYPE
#include "lvgl_prototype.h"
#endif
#ifdef STICKY_TOUCH_GAME
#include "game_runtime.h"
#include "heap_diagnostics.h"
#endif
#include "panel_image.h"
#include "sdmmc_cmd.h"

#ifdef STICKY_SERIAL_INTERPRETER
int bocfel_main(int argc, char **argv);
#endif

namespace {
constexpr char tag[] = "sticky_test";
constexpr int width = 800;
constexpr int height = 480;
constexpr size_t gray_size = width * height / 4;
constexpr size_t mono_size = width * height / 8;
constexpr gpio_num_t sd_cs = GPIO_NUM_8;
constexpr gpio_num_t sd_power = GPIO_NUM_10;
constexpr gpio_num_t sd_detect = GPIO_NUM_11;
constexpr char mount_path[] = "/sdcard";

seeed_epaper_panel_handle_t panel = nullptr;
uint8_t *gray_buffer = nullptr;
uint8_t *mono_buffer = nullptr;
Canvas *canvas = nullptr;
GT911 touch;
sdmmc_card_t *card = nullptr;
const char *sd_status = "NOT CHECKED";
bool touch_ready = false;
int touch_x = -1;
int touch_y = -1;
unsigned touch_count = 0;
const char *panel_name = "UNKNOWN";

esp_err_t output_pin(gpio_num_t pin, int value)
{
    gpio_hold_dis(pin);
    gpio_config_t config = {};
    config.pin_bit_mask = 1ULL << pin;
    config.mode = GPIO_MODE_OUTPUT;
    ESP_RETURN_ON_ERROR(gpio_config(&config), tag, "configure GPIO %d", pin);
    return gpio_set_level(pin, value);
}

esp_err_t init_display()
{
    ESP_RETURN_ON_ERROR(output_pin(sd_cs, 1), tag, "SD CS");
    // Keep an inserted card powered on the shared display/SD SPI bus.
    ESP_RETURN_ON_ERROR(output_pin(sd_power, 1), tag, "SD power");
    ESP_RETURN_ON_ERROR(output_pin(GPIO_NUM_47, 1), tag, "display power");
    vTaskDelay(pdMS_TO_TICKS(100));

    gpio_config_t detect = {};
    detect.pin_bit_mask = 1ULL << sd_detect;
    detect.mode = GPIO_MODE_INPUT;
    detect.pull_up_en = GPIO_PULLUP_ENABLE;
    ESP_RETURN_ON_ERROR(gpio_config(&detect), tag, "SD detect");
#ifdef STICKY_TOUCH_GAME
    if (!check_game_heap("after display GPIO setup")) return ESP_FAIL;
#endif
    esp_err_t error = gpio_install_isr_service(0);
    if (error != ESP_OK && error != ESP_ERR_INVALID_STATE) {
        return error;
    }

    spi_bus_config_t bus = {};
    bus.mosi_io_num = 14;
    bus.miso_io_num = 12;
    bus.sclk_io_num = 13;
    bus.quadwp_io_num = bus.quadhd_io_num = -1;
    bus.data4_io_num = bus.data5_io_num = bus.data6_io_num = bus.data7_io_num = -1;
    bus.max_transfer_sz = mono_size;
    ESP_RETURN_ON_ERROR(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO), tag, "SPI2");
#ifdef STICKY_TOUCH_GAME
    if (!check_game_heap("after display SPI bus")) return ESP_FAIL;
#endif

    spi_device_interface_config_t device = {};
    device.clock_speed_hz = 2000000;
    device.mode = 0;
    device.spics_io_num = 15;
    device.queue_size = 1;
    device.flags = SPI_DEVICE_HALFDUPLEX | SPI_DEVICE_3WIRE | SPI_DEVICE_NO_DUMMY;
    spi_device_handle_t spi = nullptr;
    ESP_RETURN_ON_ERROR(spi_bus_add_device(SPI2_HOST, &device, &spi), tag, "panel SPI");
#ifdef STICKY_TOUCH_GAME
    if (!check_game_heap("after display SPI device")) return ESP_FAIL;
#endif

    seeed_epaper_panel_config_t config = {};
    config.spi_handle = spi;
    config.pin_cs = GPIO_NUM_15;
    config.pin_dc = GPIO_NUM_16;
    config.pin_rst = GPIO_NUM_17;
    config.pin_busy = GPIO_NUM_18;
    config.pin_enable = GPIO_NUM_NC;
    config.busy_timeout_ms = 10000;
    config.reset_low_ms = config.reset_high_ms = 10;
    config.busy_level = config.enable_level = 1;
    config.busy_level_valid = config.enable_level_valid = true;
    config.mirror_x = true;
    ESP_RETURN_ON_ERROR(seeed_epaper_new_panel(SEEED_EPAPER_PANEL_SSD1677, &config, &panel),
                        tag, "detect display");
#ifdef STICKY_TOUCH_GAME
    if (!check_game_heap("after panel creation")) return ESP_FAIL;
#endif
    seeed_epaper_panel_model_t model;
    ESP_RETURN_ON_ERROR(seeed_epaper_panel_get_model(panel, &model), tag, "display model");
    panel_name = model == SEEED_EPAPER_PANEL_SSD2677 ? "SSD2677" : "SSD1677";

#ifndef STICKY_TOUCH_GAME
    gray_buffer = static_cast<uint8_t *>(heap_caps_malloc(gray_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    mono_buffer = static_cast<uint8_t *>(heap_caps_malloc(mono_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!gray_buffer || !mono_buffer) {
        return ESP_ERR_NO_MEM;
    }
    static Canvas display_canvas(width, height, gray_buffer, gray_size);
    canvas = &display_canvas;
#endif
    ESP_LOGI(tag, "Display detected: %s", panel_name);
    return ESP_OK;
}

esp_err_t refresh_screen()
{
    if (!canvas || !panel) {
        return ESP_ERR_INVALID_STATE;
    }
    canvas->clear();
    canvas->draw_rect(4, 4, width - 8, height - 8);
#ifdef STICKY_SERIAL_INTERPRETER
    canvas->draw_text(28, 24, "ZORK SERIAL PROTOTYPE", 4);
#else
    canvas->draw_text(28, 24, "STICKY HARDWARE TEST", 4);
#endif
    char line[80];
    std::snprintf(line, sizeof(line), "DISPLAY: %s", panel_name);
    canvas->draw_text(28, 90, line, 3);
#ifdef STICKY_SERIAL_INTERPRETER
    std::snprintf(line, sizeof(line), "TOUCH: NOT USED IN SERIAL MODE");
#else
    std::snprintf(line, sizeof(line), "TOUCH: %s", touch_ready ? "READY - TAP SCREEN" : "ERROR");
#endif
    canvas->draw_text(28, 145, line, 3);
    std::snprintf(line, sizeof(line), "MICROSD: %s", sd_status);
    canvas->draw_text(28, 200, line, 3);
    if (touch_x >= 0) {
        std::snprintf(line, sizeof(line), "TAP %u  X %d  Y %d", touch_count, touch_x, touch_y);
        canvas->draw_text(28, 255, line, 3);
        canvas->draw_circle(touch_x, touch_y, 16);
    }
#ifdef STICKY_SERIAL_INTERPRETER
    canvas->draw_text(28, 325, "SD: /GAMES/ZORK1.Z3", 3);
#else
    canvas->draw_text(28, 405, "SD: FAT32, NO FORMATTING", 2);
#endif
    canvas->draw_text(28, 440, "SERIAL 115200 BAUD", 2);

    make_panel_image(*canvas, mono_buffer);
    const seeed_epaper_area_t area = {0, 0, width, height};
    esp_err_t result = seeed_epaper_panel_refresh_area(
        panel, &area, mono_buffer, width / 8, SEEED_EPAPER_PIXEL_FORMAT_MONO1_MSB,
        SEEED_EPAPER_REFRESH_FULL);
    if (result == ESP_OK) {
        result = seeed_epaper_panel_standby(panel);
    }
    return result;
}

esp_err_t init_touch()
{
    ESP_RETURN_ON_ERROR(output_pin(GPIO_NUM_42, 1), tag, "touch power");
    vTaskDelay(pdMS_TO_TICKS(250));
    i2c_master_bus_config_t bus = {};
    bus.i2c_port = I2C_NUM_0;
    bus.sda_io_num = GPIO_NUM_3;
    bus.scl_io_num = GPIO_NUM_2;
    bus.clk_source = I2C_CLK_SRC_DEFAULT;
    bus.glitch_ignore_cnt = 7;
    bus.flags.enable_internal_pullup = 1;
    i2c_master_bus_handle_t handle = nullptr;
    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&bus, &handle), tag, "touch I2C");
#ifdef STICKY_TOUCH_GAME
    if (!check_game_heap("after touch I2C bus")) return ESP_FAIL;
#endif
    if (!touch.begin(21, 41, width, height, handle)) {
        return ESP_FAIL;
    }
#ifdef STICKY_TOUCH_GAME
    if (!check_game_heap("after touch controller init")) return ESP_FAIL;
#endif
    touch.setSensorResolution(480, 800);
    ESP_LOGI(tag, "Touch controller ready at 0x%02x", touch.address());
    return ESP_OK;
}

bool check_sd()
{
    if (gpio_get_level(sd_detect) != 0) {
        if (card) {
            esp_err_t result = esp_vfs_fat_sdcard_unmount(mount_path, card);
            if (result != ESP_OK) {
                ESP_LOGE(tag, "SD unmount: %s", esp_err_to_name(result));
            }
            card = nullptr;
        }
        sd_status = "NO CARD";
        return true;
    }
    if (card) {
        return true;
    }
    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.slot = SPI2_HOST;
    sdspi_device_config_t slot = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot.host_id = SPI2_HOST;
    slot.gpio_cs = sd_cs;
    esp_vfs_fat_sdmmc_mount_config_t config = {};
    config.format_if_mount_failed = false;
    config.max_files = 4;
    esp_err_t result = esp_vfs_fat_sdspi_mount(mount_path, &host, &slot, &config, &card);
#ifdef STICKY_TOUCH_GAME
    if (!check_game_heap("after SD mount attempt")) return false;
#endif
    if (result != ESP_OK) {
        card = nullptr;
        sd_status = "MOUNT ERROR";
        ESP_LOGE(tag, "SD mount failed: %s", esp_err_to_name(result));
        return true;
    }
    uint64_t total = 0, free = 0;
    result = esp_vfs_fat_info(mount_path, &total, &free);
#ifdef STICKY_TOUCH_GAME
    if (!check_game_heap("after SD capacity query")) return false;
#endif
    if (result == ESP_OK) {
        sd_status = "FAT MOUNT OK";
        ESP_LOGI(tag, "SD mounted: %llu MB total, %llu MB free",
                 static_cast<unsigned long long>(total / 1024 / 1024),
                 static_cast<unsigned long long>(free / 1024 / 1024));
    } else {
        sd_status = "INFO ERROR";
        ESP_LOGE(tag, "SD info failed: %s", esp_err_to_name(result));
    }
    return true;
}

#ifdef STICKY_SERIAL_INTERPRETER
esp_err_t init_serial_console()
{
    constexpr uart_port_t port = UART_NUM_0;
    if (!uart_is_driver_installed(port)) {
        ESP_RETURN_ON_ERROR(uart_driver_install(port, 512, 1024, 0, nullptr, 0),
                            tag, "UART driver");
    }
    uart_vfs_dev_use_driver(port);
    if (uart_vfs_dev_port_set_rx_line_endings(port, ESP_LINE_ENDINGS_CR) != 0) {
        ESP_LOGE(tag, "Failed to configure UART line endings");
        return ESP_FAIL;
    }
    return ESP_OK;
}
#endif
}  // namespace

void run_hardware_test()
{
#ifdef STICKY_TOUCH_GAME
    if (!check_game_heap("hardware startup")) return;
#endif
    gpio_deep_sleep_hold_dis();
    esp_err_t error = output_pin(GPIO_NUM_45, 1);
    if (error == ESP_OK) {
        error = output_pin(GPIO_NUM_46, 1);
    }
    if (error != ESP_OK) {
        ESP_LOGE(tag, "Power latch: %s", esp_err_to_name(error));
        return;
    }
#ifdef STICKY_TOUCH_GAME
    if (!check_game_heap("after power latch")) return;
#endif
    vTaskDelay(pdMS_TO_TICKS(100));
    error = init_display();
    if (error != ESP_OK) {
        ESP_LOGE(tag, "Display initialization failed: %s", esp_err_to_name(error));
        return;
    }
#ifdef STICKY_TOUCH_GAME
    if (!check_game_heap("after display initialization")) return;
#endif
    error = init_touch();
    touch_ready = error == ESP_OK;
    if (!touch_ready) {
        ESP_LOGE(tag, "Touch initialization failed: %s", esp_err_to_name(error));
    }
#ifdef STICKY_LVGL_PROTOTYPE
    if (!touch_ready) {
        return;
    }
    error = run_lvgl_prototype(panel, touch);
    ESP_LOGE(tag, "LVGL prototype stopped: %s", esp_err_to_name(error));
    return;
#endif
#ifdef STICKY_TOUCH_GAME
    if (!touch_ready) return;
    if (!check_game_heap("before SD mount")) return;
    if (!check_sd()) return;
    if (!check_game_heap("after SD initialization")) return;
    error = run_touch_game(panel, touch, card && std::strcmp(sd_status, "FAT MOUNT OK") == 0);
    ESP_LOGE(tag, "Touch game stopped: %s", esp_err_to_name(error));
    return;
#endif
    check_sd();
    error = refresh_screen();
    if (error != ESP_OK) {
        ESP_LOGE(tag, "Display refresh failed: %s", esp_err_to_name(error));
    }

#ifdef STICKY_SERIAL_INTERPRETER
    if (!card || std::strcmp(sd_status, "FAT MOUNT OK") != 0) {
        ESP_LOGE(tag, "Zork cannot start: FAT card not mounted");
        return;
    }
    constexpr char story_path[] = "/sdcard/games/zork1.z3";
    FILE *story = std::fopen(story_path, "rb");
    if (!story) {
        ESP_LOGE(tag, "Cannot open story %s", story_path);
        return;
    }
    std::fclose(story);
    ESP_LOGI(tag, "Story found; enabling UART0 console");
    error = init_serial_console();
    if (error != ESP_OK) {
        ESP_LOGE(tag, "Serial console initialization failed: %s", esp_err_to_name(error));
        return;
    }
    ESP_LOGI(tag, "Starting Bocfel with %s on serial console", story_path);
    char program[] = "bocfel";
    char no_config[] = "-C";
    char path[] = "/sdcard/games/zork1.z3";
    char *arguments[] = {program, no_config, path, nullptr};
    int result = bocfel_main(3, arguments);
    ESP_LOGI(tag, "Bocfel exited with status %d", result);
    return;
#endif

    bool touching = false;
    unsigned sd_poll = 0;
    while (true) {
        bool redraw = false;
        if (touch_ready) {
            GTPoint points[GT911::kMaxTouchPoints] = {};
            int count = touch.read_points(points);
            if (count < 0) {
                ESP_LOGE(tag, "Touch read failed");
                touch_ready = false;
                redraw = true;
            } else if (count > 0 && !touching) {
                touching = true;
                TouchPosition position = touch_to_screen(points[0].x, points[0].y);
                touch_x = position.x;
                touch_y = position.y;
                ++touch_count;
                ESP_LOGI(tag, "Tap %u: x=%d y=%d", touch_count, touch_x, touch_y);
                redraw = true;
            } else if (count == 0) {
                touching = false;
            }
        }
        if (++sd_poll >= 167) {
            sd_poll = 0;
            const char *before = sd_status;
            check_sd();
            redraw = redraw || std::strcmp(before, sd_status) != 0;
        }
        if (redraw) {
            error = refresh_screen();
            if (error != ESP_OK) {
                ESP_LOGE(tag, "Display refresh failed: %s", esp_err_to_name(error));
            }
        }
        vTaskDelay(pdMS_TO_TICKS(30));
    }
}
