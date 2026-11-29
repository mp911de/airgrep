#include <algorithm>
#include <cstdint>
#include <vector>

#include "check.hpp"
#include "display/display.hpp"
#include "host_panel.hpp"
#include "lvgl.h"

// A dark display shows black and renders nothing more until it lights again,
// whatever the model and the animations of the hidden screens do. A lit
// charger screen renders only what changed.

namespace {
constexpr uint32_t kStepMs = 10;

std::vector<uint16_t> pixels;
uint32_t elapsed, flushes;
lv_area_t flushed;
host::Pointer pointer;

uint32_t flushes_within(uint32_t ms) {
	flushes = 0;
	flushed = {};
	for (uint32_t at = 0; at < ms; at += kStepMs) {
		elapsed += kStepMs;
		lv_timer_handler();
	}
	return flushes;
}

display::ViewState view(display::Mode mode) {
	display::ViewState shown;
	shown.mode = mode;
	shown.wifi_network = shown.wifi_password = "";
	shown.battery = charger::BatteryStatus::charging;
	shown.battery_percent = 64;
	shown.battery_to_full_min = 80;
	return shown;
}

void goes_dark_from(display::Mode lit) {
	display::update(view(lit));
	flushes_within(1000);
	display::ViewState dark = view(display::Mode::off);
	display::update(dark);
	CHECK(flushes_within(100) > 0);
	CHECK(std::ranges::all_of(pixels, [](uint16_t pixel) { return !pixel; }));
	for (uint8_t second = 0; second < 30; second++) {
		dark.minute = second;
		dark.battery_percent = static_cast<uint8_t>(64 + second);
		display::update(dark);
		CHECK_EQUAL(0u, flushes_within(1000));
	}
}

bool within(const lv_area_t& area, const char* name) {
	lv_area_t object;
	lv_obj_get_coords(lv_obj_find_by_name(lv_screen_active(), name), &object);
	return area.x1 >= object.x1 && area.y1 >= object.y1 &&
		   area.x2 <= object.x2 && area.y2 <= object.y2;
}

void lit_charger_renders_what_changes() {
	display::ViewState shown = view(display::Mode::charger);
	display::update(shown);
	flushes_within(1000);
	for (uint8_t second = 0; second < 30; second++) {
		shown.minute = second;
		shown.health_bits = second % 2;
		shown.busiest_core_percent = second;
		display::update(shown);
		CHECK_EQUAL(0u, flushes_within(1000));
	}
	shown.battery_to_full_min = 79;
	display::update(shown);
	CHECK_EQUAL(1u, flushes_within(1000));
	CHECK(within(flushed, "line"));
	shown.battery_percent = 65;
	display::update(shown);
	CHECK_EQUAL(1u, flushes_within(1000));
	CHECK(within(flushed, "well"));
}

void home_animates_without_a_fix() {
	display::update(view(display::Mode::on));
	flushes_within(1000);
	CHECK(flushes_within(2000) > 0);
}

void off_after_home_renders_nothing() { goes_dark_from(display::Mode::on); }

void off_after_charger_renders_nothing() {
	goes_dark_from(display::Mode::charger);
}
}

int main() {
	pixels.assign(static_cast<size_t>(display::WIDTH) * display::HEIGHT, 0);
	lv_init();
	lv_tick_set_cb([] { return elapsed; });
	lv_display_t* panel = host::create_panel(
		display::WIDTH, display::HEIGHT, pixels,
		[](lv_display_t* shown, const lv_area_t* area, uint8_t*) {
			flushes++;
			flushed = *area;
			lv_display_flush_ready(shown);
		},
		pointer);
	display::create(panel, {});
	return check::run({TEST(lit_charger_renders_what_changes),
					   TEST(home_animates_without_a_fix),
					   TEST(off_after_home_renders_nothing),
					   TEST(off_after_charger_renders_nothing)});
}
