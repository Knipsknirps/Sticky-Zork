cmake_minimum_required(VERSION 3.16)

if(SDKCONFIG MATCHES "sdkconfig\\.sticky-lvgl$")
    list(APPEND EXTRA_COMPONENT_DIRS "${CMAKE_SOURCE_DIR}/.pio/libdeps/sticky-lvgl/lvgl")
endif()
if(SDKCONFIG MATCHES "sdkconfig\\.sticky-game$")
    list(APPEND EXTRA_COMPONENT_DIRS "${CMAKE_SOURCE_DIR}/.pio/libdeps/sticky-game/lvgl")
endif()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(sticky_zork)
