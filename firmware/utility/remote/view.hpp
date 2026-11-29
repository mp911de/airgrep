#pragma once

#include <string>

#include "connection.hpp"
#include "display/view_state.hpp"

namespace remote::view {
// Actions has no context pointer. Each loaded display library owns one view.
display::Actions actions();
// The backlight of the panel the display runs on. The brightness the device
// stores is shown and set on one that can be dimmed.
struct Backlight {
	bool dimmable = false, light_sensor = false;
};
// Shows what the connection read since the last call. A device with another
// serial number starts from what a user has not chosen yet.
void follow(Connection& connection, const std::string& serial,
			uint32_t greeting_seed, Backlight backlight);
void stop_conflict_work();
// Waits until the conflict engine has answered all the display asked it, at
// most this long. False when it has not.
bool wait_for_conflicts(uint32_t timeout_ms);
bool muted();
// Whether a touch landed on a touch zone since the last call.
bool clicked();
// What the display made of the last picture, as text for a human: what the
// user chose, for every report whether it shows and why not, and what the
// user asked of the display last. Empty before the first picture.
const std::string& explained();
}
