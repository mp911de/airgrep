#pragma once

#include "device.h"
#include "esp_err.h"
#include "locked_state.hpp"
#include "loop.hpp"
#include "tca9534_i2c.hpp"

namespace expander {
inline constexpr int kMaxSubscribers = 8;
inline constexpr int kI2cAddress = 0x20;
inline constexpr int kPollPeriodMs = 250;
inline constexpr int kPulseMs = 10;

struct State : StateData, LockedState<State> {};

using Completion = loop::Callable<void(esp_err_t)>;
using Handler = void (*)(const State&, uint8_t changed, void*);
bool subscribe(Handler handler, void* context = nullptr);
void init(Completion complete);
esp_err_t trigger(unsigned pin);
}
