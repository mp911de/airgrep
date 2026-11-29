#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <limits>
#include <vector>

#include "brightness/brightness.hpp"
#include "brightness/charger_screen.hpp"
#include "brightness/duty.hpp"

#define CASE_TAG "[brightness]"
#include "case.h"

using brightness::ChargerScreen;
using brightness::Controller;
using brightness::Input;
using brightness::Mode;
using brightness::Parameters;

namespace {
constexpr float kStep = 0.02f;
constexpr Parameters kDefaults{};
// One step of the ramp, with room for rounding.
constexpr float kRatio = kDefaults.step_ratio * 1.0001f;

Input automatic(float lux, float adjustment = 0) {
	Input input{};
	input.mode = Mode::automatic;
	input.lux = lux;
	input.adjustment = adjustment;
	return input;
}

Input manual(float setting) {
	Input input{};
	input.manual = setting;
	return input;
}

long steps(float seconds) { return std::lround(seconds / kStep); }

float run(Controller& controller, const Input& input, float seconds) {
	float level = controller.level();
	for (long step = 0; step < steps(seconds); ++step) {
		level = controller.update(input, kStep);
	}
	return level;
}

float settled(float lux, float adjustment) {
	Controller controller;
	return controller.update(automatic(lux, adjustment), kStep);
}

// Seconds until the level is within 5 % of where this input ends.
float settling_time(Controller& controller, const Input& input, float end) {
	float t = 0;
	while (t < 600 && std::fabs(controller.level() / end - 1) > 0.05f) {
		controller.update(input, kStep);
		t += kStep;
	}
	return t;
}

constexpr bool within(float t, float from, float until) {
	return t >= from && t < until;
}

struct Trace {
	float seconds;
	float (*lux)(float t);
};

constexpr Trace kCloud{
	90, [](float t) { return within(t, 10, 40) ? 3000.0f : 30000.0f; }};
constexpr Trace kTurnIntoSun{
	30, [](float t) {
		return t < 5 ? 2000.0f : t < 6 ? 2000 + (t - 5) * 78000 : 80000.0f;
	}};
constexpr Trace kSunset{
	660, [](float t) {
		return 10000 * std::pow(10.0f, -4 * std::fmin(t, 600.0f) / 600);
	}};
constexpr Trace kTunnel{
	200, [](float t) { return within(t, 0, 5) ? 50000.0f : 5.0f; }};

template <typename Each>
void play(const Trace& played, Each each) {
	Controller controller;
	const int steps = static_cast<int>(played.seconds / kStep);
	for (int step = 0; step <= steps; ++step) {
		const float t = static_cast<float>(step) * kStep;
		controller.update(automatic(played.lux(t)), kStep);
		each(t, controller);
	}
}
}

CASE(monotonic, "A higher adjustment never dims and a lower never brightens") {
	for (int quarter_decade = -4; quarter_decade <= 24; ++quarter_decade) {
		const float lux =
			std::pow(10.0f, static_cast<float>(quarter_decade) * 0.25f);
		float below = 0;
		for (int twentieth = -24; twentieth <= 24; ++twentieth) {
			const float level =
				settled(lux, static_cast<float>(twentieth) * 0.05f);
			TEST_ASSERT_TRUE(level >= below);
			below = level;
		}
		TEST_ASSERT_TRUE(settled(lux, -1) < settled(lux, 1));
	}
}

CASE(more_light, "More light never dims the display") {
	for (int quarter = -4; quarter <= 4; ++quarter) {
		const float adjustment = static_cast<float>(quarter) * 0.25f;
		float below = 0;
		for (int tenth_decade = -10; tenth_decade <= 60; ++tenth_decade) {
			const float lux =
				std::pow(10.0f, static_cast<float>(tenth_decade) * 0.1f);
			const float level = settled(lux, adjustment);
			TEST_ASSERT_TRUE(level >= below);
			below = level;
		}
	}
}

CASE(immediate, "An adjustment moves the target in the same update") {
	Controller controller;
	run(controller, automatic(3000), 1);
	// The adapted level is still far above this light.
	controller.update(automatic(30), kStep);
	const float target = controller.target();
	const float level = controller.level();
	controller.update(automatic(30, -0.5f), kStep);
	TEST_ASSERT_TRUE(controller.target() < target);
	TEST_ASSERT_TRUE(controller.level() < level);
	controller.update(automatic(30, 0.5f), kStep);
	TEST_ASSERT_TRUE(controller.target() > target);
}

CASE(asymmetry, "The display follows more light much faster than less") {
	Controller up, down;
	run(up, automatic(100), 1);
	run(down, automatic(10000), 1);
	const float rise = settling_time(up, automatic(10000), settled(10000, 0));
	const float fall = settling_time(down, automatic(100), settled(100, 0));
	TEST_ASSERT_TRUE(rise < 10);
	TEST_ASSERT_TRUE(fall > 5 * rise);
}

CASE(glint, "A single bright sample does not flash the display") {
	Controller controller;
	const float before = run(controller, automatic(1), 5);
	const float adapted = controller.adapted_log_lux();
	const float during = controller.update(automatic(100000), kStep);
	TEST_ASSERT_TRUE(controller.adapted_log_lux() - adapted <=
					 kDefaults.rise_cap_decades_per_s * kStep * 1.001f);
	TEST_ASSERT_TRUE(during <= before * kRatio);
	float peak = during;
	for (long step = 0; step < steps(10); ++step) {
		peak = std::fmax(peak, controller.update(automatic(1), kStep));
	}
	TEST_ASSERT_TRUE(peak <= before * 1.05f);
}

CASE(limits, "The level stays between the floor and full output") {
	const float samples[] = {0,
							 -5,
							 1e-6f,
							 1,
							 86100,
							 1e9f,
							 std::numeric_limits<float>::max(),
							 std::numeric_limits<float>::infinity(),
							 std::numeric_limits<float>::quiet_NaN()};
	for (const Mode mode : {Mode::automatic, Mode::manual}) {
		for (const float setting : {-5.0f, -1.0f, 0.0f, 1.0f, 5.0f}) {
			Controller controller;
			for (const float lux : samples) {
				Input input{};
				input.mode = mode;
				input.lux = lux;
				input.adjustment = setting;
				input.manual = setting;
				for (const float elapsed : {0.0f, kStep, 3600.0f, -1.0f}) {
					const float level = controller.update(input, elapsed);
					TEST_ASSERT_TRUE(level >= kDefaults.floor * 0.9999f);
					TEST_ASSERT_TRUE(level <= 1);
				}
			}
		}
	}
	TEST_ASSERT_TRUE(settled(0, -1) >= kDefaults.floor * 0.9999f);
	TEST_ASSERT_TRUE(settled(86100, 0) == 1);
}

CASE(not_a_number, "A sample that is not a number keeps the adapted level") {
	Controller controller;
	run(controller, automatic(1000), 1);
	const float adapted = controller.adapted_log_lux();
	controller.update(automatic(std::numeric_limits<float>::quiet_NaN()), 10);
	TEST_ASSERT_TRUE(controller.adapted_log_lux() == adapted);
}

CASE(step_ratio, "No update changes the level by more than the step ratio") {
	Controller controller;
	const Input inputs[] = {automatic(1),       automatic(100000),
							manual(0),          manual(1),
							automatic(300, -1), automatic(300, 1)};
	// The first update takes its target without a ramp.
	controller.update(inputs[0], kStep);
	for (const float elapsed : {0.001f, kStep, 1.0f, 60.0f}) {
		for (const Input& input : inputs) {
			for (int i = 0; i < 50; ++i) {
				const float before = controller.level();
				const float level = controller.update(input, elapsed);
				TEST_ASSERT_TRUE(level <= before * kRatio);
				TEST_ASSERT_TRUE(level >= before / kRatio);
			}
		}
	}
}

CASE(hold, "After dimming by hand the level does not rise for the hold time") {
	Controller controller;
	run(controller, automatic(100), 5);
	// Out of the shadow: the display is on its way up.
	float above = run(controller, automatic(30000), 0.5f);
	for (long step = 0; step < steps(kDefaults.hold_s) - 1; ++step) {
		const float level = controller.update(automatic(30000, -0.1f), kStep);
		TEST_ASSERT_TRUE(level <= above);
		above = level;
	}
	const float held = controller.level();
	TEST_ASSERT_TRUE(controller.target() > held);
	TEST_ASSERT_TRUE(run(controller, automatic(30000, -0.1f), 10) > held);
}

CASE(hold_brighter, "After brightening by hand the level does not fall") {
	Controller controller;
	run(controller, automatic(30000), 5);
	// Into the shadow: the display is on its way down.
	float below = run(controller, automatic(100), 25);
	TEST_ASSERT_TRUE(below < 1);
	for (long step = 0; step < steps(kDefaults.hold_s) - 1; ++step) {
		const float level = controller.update(automatic(100, 0.02f), kStep);
		TEST_ASSERT_TRUE(level >= below);
		below = level;
	}
	TEST_ASSERT_TRUE(controller.target() < below);
}

CASE(manual_mode, "Manual maps the setting to a level, even steps look even") {
	Controller controller;
	TEST_ASSERT_TRUE(controller.update(manual(1), kStep) == 1);
	const float low = run(controller, manual(0), 30);
	TEST_ASSERT_TRUE(std::fabs(low / kDefaults.floor - 1) < 0.001f);
	const float half = run(controller, manual(0.5f), 30);
	TEST_ASSERT_TRUE(std::fabs(half * half / kDefaults.floor - 1) < 0.01f);
	// The light does not matter.
	Input bright = manual(0.5f);
	bright.lux = 100000;
	TEST_ASSERT_TRUE(run(controller, bright, 5) == half);
}

CASE(cloud, "A passing cloud dims slowly and the sun returns fast") {
	float before = 0, after_5_s = 0, lowest = 1, back_at = 0;
	play(kCloud, [&](float t, const Controller& controller) {
		const float level = controller.level();
		if (t < 10) {
			before = level;
		} else if (t < 40) {
			lowest = std::fmin(lowest, level);
			if (t < 15) {
				after_5_s = level;
			}
		} else if (back_at == 0 && level >= before * 0.95f) {
			back_at = t;
		}
	});
	TEST_ASSERT_TRUE(before == 1);
	TEST_ASSERT_TRUE(after_5_s > 0.9f * before);
	TEST_ASSERT_TRUE(lowest < before);
	TEST_ASSERT_TRUE(back_at > 0 && back_at < 45);
}

CASE(turn_into_sun, "A turn into the sun reaches full output in seconds") {
	float full_at = 0, last = 0;
	play(kTurnIntoSun, [&](float t, const Controller& controller) {
		TEST_ASSERT_TRUE(controller.level() >= last);
		last = controller.level();
		if (full_at == 0 && last == 1) {
			full_at = t;
		}
	});
	TEST_ASSERT_TRUE(full_at > 5 && full_at < 12);
}

CASE(sunset, "A sunset dims without a rise and ends near the curve") {
	float last = 1;
	play(kSunset, [&](float, const Controller& controller) {
		TEST_ASSERT_TRUE(controller.level() <= last);
		last = controller.level();
	});
	const float end = settled(1, 0);
	TEST_ASSERT_TRUE(last >= end && last < end * 1.1f);
}

CASE(tunnel, "A sudden dark dims over the time the eye takes") {
	float start = 0, after_2_s = 0, last = 1;
	play(kTunnel, [&](float t, const Controller& controller) {
		TEST_ASSERT_TRUE(controller.level() <= last);
		last = controller.level();
		if (t < 5) {
			start = last;
		} else if (t < 7) {
			after_2_s = last;
		}
	});
	TEST_ASSERT_TRUE(after_2_s > 0.5f * start);
	const float end = settled(5, 0);
	TEST_ASSERT_TRUE(last >= end && last < end * 1.05f);
}

CASE(adjustment_steps, "Ten automatic steps bend the curve as documented") {
	TEST_ASSERT_TRUE(brightness::adjustment_at(5, 5) == 0);
	TEST_ASSERT_TRUE(brightness::adjustment_at(10, 5) == 1);
	TEST_ASSERT_FLOAT_WITHIN(1e-6f, -0.8f, brightness::adjustment_at(1, 5));
	// docs/brightness-curves.html, "Automatic: level by ambient light".
	TEST_ASSERT_FLOAT_WITHIN(0.0005f, 0.083f, settled(1, 0));
	TEST_ASSERT_FLOAT_WITHIN(1e-5f, kDefaults.floor,
							 settled(1, brightness::adjustment_at(1, 5)));
	TEST_ASSERT_FLOAT_WITHIN(0.005f, 0.76f,
							 settled(10000, brightness::adjustment_at(1, 5)));
	for (int step = 5; step <= 10; ++step) {
		TEST_ASSERT_TRUE(settled(10000, brightness::adjustment_at(step, 5)) ==
						 1);
	}
}

CASE(duty_levels, "A level maps to a duty between the dimmest and brightest") {
	TEST_ASSERT_EQUAL(31, brightness::duty_at(1, 1, 31));
	TEST_ASSERT_EQUAL(16, brightness::duty_at(0.5f, 1, 31));
	TEST_ASSERT_EQUAL(3, brightness::duty_at(0.083f, 1, 31));
	TEST_ASSERT_EQUAL(1, brightness::duty_at(kDefaults.floor, 1, 31));
	TEST_ASSERT_EQUAL(4, brightness::duty_at(kDefaults.floor, 4, 31));
	TEST_ASSERT_EQUAL(4, brightness::duty_at(0, 4, 31));
	TEST_ASSERT_EQUAL(31, brightness::duty_at(2, 1, 31));
	uint8_t below = 0;
	for (int i = 0; i <= 1000; ++i) {
		const uint8_t duty =
			brightness::duty_at(static_cast<float>(i) / 1000, 2, 31);
		TEST_ASSERT_TRUE(duty >= below && duty >= 2 && duty <= 31);
		below = duty;
	}
}

CASE(duty_ramp, "The duty moves one value per call and rests on its target") {
	TEST_ASSERT_EQUAL(2, brightness::step_duty_toward(1, 31));
	TEST_ASSERT_EQUAL(30, brightness::step_duty_toward(31, 5));
	TEST_ASSERT_EQUAL(31, brightness::step_duty_toward(31, 31));
}

CASE(charger_screen_entry, "Entering charger mode starts the timeout") {
	constexpr uint32_t period = brightness::kChargerScreenMs;
	ChargerScreen screen;
	TEST_ASSERT_TRUE(screen.shown(false, false, 0, 0));
	TEST_ASSERT_TRUE(screen.shown(false, false, 0, 10 * period));
	TEST_ASSERT_TRUE(screen.shown(true, false, 0, 10 * period + 20));
	TEST_ASSERT_TRUE(screen.shown(true, false, 0, 11 * period + 19));
	TEST_ASSERT_FALSE(screen.shown(true, false, 0, 11 * period + 20));
	TEST_ASSERT_FALSE(screen.shown(true, false, 0, 20 * period));
}

CASE(charger_screen_touch,
	 "A touch wakes the charger screen for another period") {
	constexpr uint32_t period = brightness::kChargerScreenMs;
	ChargerScreen screen;
	TEST_ASSERT_TRUE(screen.shown(true, false, 0, 0));
	TEST_ASSERT_FALSE(screen.shown(true, false, 0, period));
	TEST_ASSERT_TRUE(screen.shown(true, true, 0, 20 * period));
	TEST_ASSERT_TRUE(screen.shown(true, false, 0, 21 * period - 1));
	TEST_ASSERT_FALSE(screen.shown(true, false, 0, 21 * period));
}

CASE(charger_screen_cause, "Only a new health cause wakes the charger screen") {
	constexpr uint32_t period = brightness::kChargerScreenMs;
	ChargerScreen screen;
	TEST_ASSERT_TRUE(screen.shown(true, false, 0, 0));
	TEST_ASSERT_FALSE(screen.shown(true, false, 0, period));
	TEST_ASSERT_TRUE(screen.shown(true, false, 0b01, 30 * period));
	TEST_ASSERT_FALSE(screen.shown(true, false, 0b01, 31 * period));
	TEST_ASSERT_TRUE(screen.shown(true, false, 0b11, 31 * period + 1));
	TEST_ASSERT_FALSE(screen.shown(true, false, 0b10, 32 * period + 1));
	TEST_ASSERT_TRUE(screen.shown(false, false, 0b10, 32 * period + 2));
}

CASE(charger_screen_boot, "A boot into charger mode shows the screen first") {
	ChargerScreen screen;
	TEST_ASSERT_TRUE(screen.shown(true, false, 0, 60000));
	TEST_ASSERT_TRUE(
		screen.shown(true, false, 0, 60000 + brightness::kChargerScreenMs - 1));
	TEST_ASSERT_FALSE(
		screen.shown(true, false, 0, 60000 + brightness::kChargerScreenMs));
}

CASE(charger_screen_wrap,
	 "A dark charger screen stays dark as the clock wraps") {
	ChargerScreen screen;
	const uint32_t start = 0xFFFFFFFFu - 5000;
	TEST_ASSERT_TRUE(screen.shown(true, false, 0, start));
	TEST_ASSERT_TRUE(screen.shown(true, false, 0, 4000));
	TEST_ASSERT_FALSE(screen.shown(true, false, 0, 5000));
	TEST_ASSERT_FALSE(screen.shown(true, false, 0, start + 1));
}

CASE(fade_mirrors_ramp,
	 "A fading screen ramps down through the duties it ramped up through") {
	std::vector<uint8_t> up{0}, down{31};
	while (up.back() != 31) {
		up.push_back(brightness::ramp_duty(true, true, up.back(), 31));
	}
	while (down.back() != 0) {
		down.push_back(brightness::ramp_duty(false, true, down.back(), 31));
	}
	std::ranges::reverse(down);
	TEST_ASSERT_TRUE(up == down);
}

CASE(fade_other_screen, "Any other screen is off at once") {
	TEST_ASSERT_EQUAL(0, brightness::ramp_duty(false, false, 31, 31));
}
