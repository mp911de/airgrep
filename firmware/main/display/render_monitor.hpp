#pragma once

#include "esp_err.h"
#include "lvgl.h"

namespace display {
esp_err_t monitor_rendering(lv_display_t* panel);
void stop_monitoring();
esp_err_t register_render_monitor_command();
}
