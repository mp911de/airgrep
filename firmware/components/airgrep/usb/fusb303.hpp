#pragma once

#include "device.h"
#include "esp_err.h"
#include "fusb303_i2c.hpp"
#include "locked_state.hpp"
#include "loop.hpp"

namespace fusb {
inline constexpr int kI2cAddress = 0x21;
inline constexpr int kPollPeriodMs = 250;
inline constexpr int kMaxSubscribers = 2;
// tEN: no I2C access within 100 ms after a soft reset. At power-up it ran out
// before boot.
inline constexpr int kResetDelayMs = 100;

struct State : StateData, LockedState<State> {};

using Completion = loop::Callable<void(esp_err_t)>;
// Called on the loop after every complete Poll.
using Handler = void (*)(const State&, void*);
bool subscribe(Handler handler, void* context = nullptr);
void init(Completion complete);
// Posts the soft reset. The outcome shows in State on the next poll.
esp_err_t reset();
}
