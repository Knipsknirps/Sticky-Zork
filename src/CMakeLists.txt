set(sticky_requirements adventure_ui bocfel seeed_epaper gt911 esp_driver_gpio
    esp_driver_spi esp_driver_i2c fatfs sdmmc esp_timer esp_driver_uart)
if(SDKCONFIG MATCHES "sdkconfig\\.sticky-lvgl$")
    list(APPEND sticky_requirements lvgl ble_keyboard bt esp_hid nvs_flash)
endif()
set(sticky_game_sources)
if(SDKCONFIG MATCHES "sdkconfig\\.sticky-game(-qemu|-standalone)?$")
    list(APPEND sticky_requirements lvgl ble_keyboard nvs_flash)
    list(APPEND sticky_game_sources "game_runtime.cpp" "game_storage.cpp" "game_ui.cpp")
endif()
if(SDKCONFIG MATCHES "sdkconfig\\.sticky-game-qemu$")
    list(APPEND sticky_requirements esp_psram)
endif()

idf_component_register(
    SRCS "main.cpp" "hardware_test.cpp" "lvgl_prototype.cpp" "keyboard_ui.cpp"
         "graphics/canvas.cpp" "graphics/font.cpp" "graphics/panel_image.cpp"
         ${sticky_game_sources}
    INCLUDE_DIRS "." "graphics"
    REQUIRES ${sticky_requirements}
)
