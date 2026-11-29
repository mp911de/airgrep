#include "brightness/brightness.hpp"

#include <algorithm>
#include <cmath>

namespace brightness {
void Controller::adapt(float lux, float elapsed_s) {
	if (std::isnan(lux)) {
		return;
	}
	// A dark or negative sample has no logarithm, it is the floor.
	const float sample = lux > 0 ? std::clamp(std::log10(lux), p_.floor_log_lux,
											  p_.ceiling_log_lux)
								 : p_.floor_log_lux;
	if (!adapted_once_) {
		adapted_ = sample;
		adapted_once_ = true;
		return;
	}
	const float difference = sample - adapted_;
	if (difference > 0) {
		const float follow = 1 - std::exp(-elapsed_s / p_.tau_up_s);
		adapted_ += std::min(difference * follow,
							 p_.rise_cap_decades_per_s * elapsed_s);
	} else {
		adapted_ += difference * (1 - std::exp(-elapsed_s / p_.tau_down_s));
	}
}

float Controller::aim(const Input& input) const {
	const float log_floor = std::log10(p_.floor);
	float log_level = 0;
	if (input.mode == Mode::manual) {
		log_level = log_floor * (1 - std::clamp(input.manual, 0.0f, 1.0f));
	} else {
		const float span = p_.pivot_log_lux - p_.floor_log_lux;
		const float darkness =
			std::clamp((p_.pivot_log_lux - adapted_) / span, 0.0f, 1.0f);
		const float weight =
			p_.weight_bright + (p_.weight_dark - p_.weight_bright) * darkness;
		// Above the pivot the curve is full output, so an adjustment still
		// dims in full sun.
		log_level =
			std::min(p_.exponent * (adapted_ - p_.pivot_log_lux), 0.0f) +
			std::clamp(input.adjustment, -1.0f, 1.0f) * weight;
	}
	return std::pow(10.0f, std::clamp(log_level, log_floor, 0.0f));
}

float Controller::update(const Input& input, float elapsed_s) {
	elapsed_s = elapsed_s > 0 ? elapsed_s : 0;
	adapt(input.lux, elapsed_s);
	target_ = aim(input);

	const float setting =
		input.mode == Mode::manual ? input.manual : input.adjustment;
	if (!shown_once_) {
		level_ = target_;
		shown_once_ = true;
	} else if (input.mode == mode_ && setting != setting_) {
		held_direction_ = setting > setting_ ? 1 : -1;
		hold_left_s_ = p_.hold_s;
	} else {
		hold_left_s_ = std::max(hold_left_s_ - elapsed_s, 0.0f);
	}
	mode_ = input.mode;
	setting_ = setting;

	const bool rises = target_ > level_;
	if (hold_left_s_ > 0 && rises != (held_direction_ > 0)) {
		return level_;
	}
	const float ratio =
		std::pow(p_.step_ratio, std::min(elapsed_s / p_.step_period_s, 1.0f));
	level_ = rises ? std::min(level_ * ratio, target_)
				   : std::max(level_ / ratio, target_);
	return level_;
}
}
