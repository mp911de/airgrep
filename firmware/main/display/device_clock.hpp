#pragma once

#include <ctime>

#include "display/display_model.hpp"

namespace display {
// The time of the device: its system clock in the zone in use, shown from the
// start. A time sync with the ADSBee only makes it more exact. The zone
// abbreviation is valid until the next call.
Clock device_clock(time_t now);
}
