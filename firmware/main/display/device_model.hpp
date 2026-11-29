#pragma once

#include "display/view_state.hpp"
#include "esp_err.h"

namespace display {
// Subscribes the Model to its sources. An Event published before is not
// lost: the first update reads every source.
esp_err_t subscribe_model();
// Reads the State of every source that published since the last call and the
// conflict State, and each minute the clock, the settings and the States of
// the device. Returns the ViewState when what the screen shows changed, valid
// until the next call. Call on the display task, once per pass.
const ViewState* update_model(bool starting, bool installing);
// The Actions of a display panel, with those that change the settings of the
// device bound: altitude filter, time zone, own ship, and the mute of a
// Target, which Traffic holds. The change is in the next ViewState. The click
// of a touch zone is the short beep of the buzzer.
Actions with_device_settings(Actions actions);
}
