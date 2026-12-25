idf_component_register(
    SRCS "main.cpp" "hardware_test.cpp" "graphics/canvas.cpp" "graphics/font.cpp"
         "graphics/panel_image.cpp"
    INCLUDE_DIRS "." "graphics"
    REQUIRES adventure_ui bocfel seeed_epaper gt911 esp_driver_gpio esp_driver_spi esp_driver_i2c
             fatfs sdmmc esp_timer esp_driver_usb_serial_jtag
)
