#pragma once

#include "esp_err.h"

namespace display {
esp_err_t start_panel();
esp_err_t register_panel_commands();
void hand_over();
}
