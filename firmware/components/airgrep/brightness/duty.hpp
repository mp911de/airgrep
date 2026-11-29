#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace brightness {
// The duty for a level of the Controller, taken as linear in luminance. A
// level below the dimmest duty shows as the dimmest.
inline uint8_t duty_at(float level, uint8_t dimmest, uint8_t brightest) {
	return static_cast<uint8_t>(
		std::clamp(std::lround(level * static_cast<float>(brightest)),
				   long{dimmest}, long{brightest}));
}

constexpr uint8_t step_duty_toward(uint8_t shown, uint8_t target) {
	return static_cast<uint8_t>(shown < target   ? shown + 1
								: shown > target ? shown - 1
												 : shown);
}
}
