#pragma once

#include <cstdint>

#include "device.h"
#include "esp_err.h"
#include "locked_state.hpp"
#include "wifi_protocol.hpp"

namespace wifi {
inline constexpr char kApPassword[] = "airgrep-wifi";
inline constexpr int kApChannel = 11;
inline constexpr int kApPollPeriodMs = 60000;

struct State : StateData, LockedState<State> {};

esp_err_t prepare(const char* device_id);
esp_err_t start();
esp_err_t apply_wifi_state();
esp_err_t query_access_point();
}
