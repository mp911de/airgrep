#pragma once

#include "device.h"
#include "esp_err.h"
#include "locked_state.hpp"
#include "loop.hpp"
#include "max17048_i2c.hpp"

namespace battery {
inline constexpr int kI2cAddress = 0x36;
inline constexpr int kPollPeriodMs = 2000;

struct State : StateData, LockedState<State> {};

using Completion = loop::Callable<void(esp_err_t)>;
void init(Completion complete);
}
