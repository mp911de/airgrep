#pragma once

#include "display/view_state.hpp"
#include "esp_err.h"

namespace display {
esp_err_t subscribe_model();
const ViewState* update_model(bool starting, bool installing);
Actions with_device_settings(Actions actions);
}
