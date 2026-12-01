#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "display/settings.hpp"

namespace display::pressure_setting {
struct Range {
	int32_t lowest, highest;
	size_t fewest_digits, most_digits;
};

constexpr Range get_valid_range(PressureUnit unit) {
	return unit == PressureUnit::inhg ? Range{2500, 3250, 4, 4}
									  : Range{850, 1099, 3, 4};
}

constexpr std::optional<int32_t> parse(std::string_view draft,
									   PressureUnit unit) {
	const Range allowed = get_valid_range(unit);
	if (draft.size() < allowed.fewest_digits ||
		draft.size() > allowed.most_digits || draft.front() == '0') {
		return std::nullopt;
	}
	int32_t setting = 0;
	for (const char digit : draft) {
		if (digit < '0' || digit > '9') {
			return std::nullopt;
		}
		setting = setting * 10 + (digit - '0');
	}
	if (setting < allowed.lowest || setting > allowed.highest) {
		return std::nullopt;
	}
	return setting;
}
}
