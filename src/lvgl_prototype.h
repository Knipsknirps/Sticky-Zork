#pragma once

#include "epaper_panel.h"
#include "esp_err.h"

class GT911;

esp_err_t run_lvgl_prototype(seeed_epaper_panel_handle_t panel, GT911 &touch);
