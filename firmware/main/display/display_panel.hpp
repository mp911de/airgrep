#pragma once

#include "esp_err.h"

// The display panel of this board. A board without one starts nothing and
// registers no command.
namespace display {
// Call after the display settings are loaded: the display panel shows them.
esp_err_t start_panel();
esp_err_t register_panel_commands();
// Shows the install screen, then turns the backlight off and every pixel
// black, and returns with the display task stopped. Returns at once when the
// panel does not run or is already dark.
void hand_over();
}
