#pragma once

#include <cstdint>

// Display brightness from ambient light. Illuminance is filtered in decades
// of lux to follow the adaptation of the eye, a power law turns the adapted
// level into luminance, and the output moves in steps below what the eye
// tells apart.
//
// A level is linear luminance relative to the brightest the panel gives, in
// floor to 1. Turning it into a duty cycle or a register value is the
// caller's concern.

namespace brightness {
enum class Mode : uint8_t { manual, automatic };

struct Parameters {
	// The range of the sensor that matters, in log10 lux.
	float floor_log_lux = 0;
	float ceiling_log_lux = 5;
	// Time constants of adaptation to more and to less light.
	float tau_up_s = 1.5f;
	float tau_down_s = 30;
	// The adapted level rises no faster, whatever the sample says.
	float rise_cap_decades_per_s = 1;
	// log10 level = exponent * (log10 lux - pivot), full output at the pivot.
	float exponent = 0.27f;
	float pivot_log_lux = 4;
	// Decades of luminance a full adjustment adds at the floor and at the
	// pivot. Both positive: an adjustment never reverses.
	float weight_dark = 1;
	float weight_bright = 0.15f;
	float floor = 0.02f;
	// The output changes by at most this ratio per step period.
	float step_ratio = 1.02f;
	float step_period_s = 0.02f;
	// After an adjustment the output does not move against it for this long.
	float hold_s = 3;
};

// More light never dims the display and a higher adjustment never does.
constexpr bool valid(const Parameters& p) {
	const float span = p.pivot_log_lux - p.floor_log_lux;
	return span > 0 && p.ceiling_log_lux >= p.pivot_log_lux && p.tau_up_s > 0 &&
		   p.tau_down_s > 0 && p.rise_cap_decades_per_s > 0 &&
		   p.weight_dark > 0 && p.weight_bright > 0 &&
		   p.exponent * span > p.weight_dark - p.weight_bright &&
		   p.exponent * span > p.weight_bright - p.weight_dark && p.floor > 0 &&
		   p.floor < 1 && p.step_ratio > 1 && p.step_period_s > 0 &&
		   p.hold_s >= 0;
}
static_assert(valid(Parameters{}));

struct Input {
	Mode mode = Mode::manual;
	// A sample of the sensor. One that is not a number leaves the adapted
	// level as it is.
	float lux = 0;
	// Automatic: -1 dimmer to 1 brighter, 0 is the curve as it is.
	float adjustment = 0;
	// Manual: 0 the floor to 1 full output, even steps look even.
	float manual = 1;
};

// The adjustment of a display that counts steps from 1: the neutral step is
// the curve as it is.
constexpr float adjustment_at(int step, int neutral) {
	return static_cast<float>(step - neutral) / static_cast<float>(neutral);
}

class Controller {
   public:
	constexpr Controller() = default;
	explicit constexpr Controller(const Parameters& parameters)
		: p_(parameters) {}

	// The level to show after elapsed_s more seconds. The first call takes
	// its target without a ramp.
	float update(const Input& input, float elapsed_s);

	float level() const { return level_; }
	float target() const { return target_; }
	float adapted_log_lux() const { return adapted_; }

   private:
	void adapt(float lux, float elapsed_s);
	float aim(const Input& input) const;

	Parameters p_{};
	bool adapted_once_ = false, shown_once_ = false;
	float adapted_ = 0;
	float target_ = 1, level_ = 1;
	Mode mode_ = Mode::manual;
	float setting_ = 0;
	// Against a rise after dimming, against a fall after brightening.
	int held_direction_ = 0;
	float hold_left_s_ = 0;
};
}
