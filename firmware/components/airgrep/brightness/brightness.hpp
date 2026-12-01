#pragma once

#include <cstdint>

namespace brightness {
enum class Mode : uint8_t { manual, automatic };

struct Parameters {
	float floor_log_lux = 0;
	float ceiling_log_lux = 5;
	float tau_up_s = 1.5f;
	float tau_down_s = 30;
	float rise_cap_decades_per_s = 1;
	float exponent = 0.27f;
	float pivot_log_lux = 4;
	float weight_dark = 1;
	float weight_bright = 0.15f;
	float floor = 0.02f;
	float step_ratio = 1.02f;
	float step_period_s = 0.02f;
	float hold_s = 3;
};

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
	float lux = 0;
	float adjustment = 0;
	float manual = 1;
};

constexpr float adjustment_at(int step, int neutral) {
	return static_cast<float>(step - neutral) / static_cast<float>(neutral);
}

class Controller {
   public:
	constexpr Controller() = default;
	explicit constexpr Controller(const Parameters& parameters)
		: p_(parameters) {}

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
	int held_direction_ = 0;
	float hold_left_s_ = 0;
};
}
