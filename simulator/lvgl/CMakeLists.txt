cmake_minimum_required(VERSION 3.20)
project(sticky_lvgl_simulator LANGUAGES C CXX)

include(FetchContent)
set(LV_CONF_SKIP ON CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
add_compile_definitions(LV_CONF_SKIP=1 LV_FONT_MONTSERRAT_16=1 LV_FONT_MONTSERRAT_24=1)
FetchContent_Declare(lvgl
    GIT_REPOSITORY https://github.com/lvgl/lvgl.git
    GIT_TAG a57f5f6880774798fed780267f0c7f7ed28e4973
    GIT_SHALLOW FALSE)
FetchContent_MakeAvailable(lvgl)

add_library(sticky_lvgl_sim SHARED simulator.cpp ../../src/keyboard_ui.cpp
    ../../src/graphics/sticky_input_font.c)
target_compile_features(sticky_lvgl_sim PRIVATE cxx_std_17)
target_compile_definitions(sticky_lvgl_sim PRIVATE STICKY_LVGL_PROTOTYPE)
target_include_directories(sticky_lvgl_sim PRIVATE ../../src)
target_link_libraries(sticky_lvgl_sim PRIVATE lvgl)
