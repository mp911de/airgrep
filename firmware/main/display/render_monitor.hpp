#pragma once

#include "esp_err.h"
#include "lvgl.h"

// The render monitor of the debug build. It records the phase LVGL is in,
// the frame rate and the render and flush times of a panel, where the console
// reads them while the LVGL thread stands still. A stop of the LVGL thread is
// logged, and so is its end.
namespace display {
// Call on the LVGL thread, before the first frame.
esp_err_t monitor_rendering(lv_display_t* panel);
// The LVGL thread stops for good on purpose, so its silence is no stop.
void stop_monitoring();
esp_err_t register_render_monitor_command();
}
