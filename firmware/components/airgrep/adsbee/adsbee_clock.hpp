#pragma once

#include <cstdint>

#include "adsbee_protocol.hpp"
#include "esp_err.h"
#include "locked_state.hpp"

namespace adsbee::timesync {
struct State : StateData, LockedState<State> {};

esp_err_t start();
esp_err_t schedule_gnss_time_sync();
}
