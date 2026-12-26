set(sticky_requirements adventure_ui bocfel seeed_epaper gt911 esp_driver_gpio
    esp_driver_spi esp_driver_i2c fatfs sdmmc esp_timer esp_driver_uart)
set(sticky_sources "main.cpp" "hardware_test.cpp" "lvgl_prototype.cpp" "keyboard_ui.cpp"
    "graphics/canvas.cpp" "graphics/font.cpp" "graphics/panel_image.cpp")
if(SDKCONFIG MATCHES "sdkconfig\\.sticky-lvgl$")
    list(APPEND sticky_requirements lvgl ble_keyboard bt esp_hid nvs_flash)
    list(APPEND sticky_sources "graphics/sticky_input_font.c")
endif()

idf_component_register(
    SRCS ${sticky_sources}
    INCLUDE_DIRS "." "graphics"
    REQUIRES ${sticky_requirements}
)
