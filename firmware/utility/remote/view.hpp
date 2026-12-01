#pragma once

#include <string>

#include "connection.hpp"
#include "display/view_state.hpp"

namespace remote::view {
display::Actions actions();
struct Backlight {
	bool dimmable = false, light_sensor = false;
};
void follow(Connection& connection, const std::string& serial,
			uint32_t greeting_seed, Backlight backlight);
void stop_conflict_work();
bool wait_for_conflicts(uint32_t timeout_ms);
bool muted();
bool clicked();
const std::string& explained();
}
