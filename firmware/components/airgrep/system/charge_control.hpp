#pragma once

#include "charger/charge_target.hpp"
#include "esp_err.h"

namespace charge_control {
esp_err_t init();
charger::ControlMode get_charger_mode();
esp_err_t set_charger_mode(charger::ControlMode mode);
const char* get_charger_mode_name(charger::ControlMode mode);
}
