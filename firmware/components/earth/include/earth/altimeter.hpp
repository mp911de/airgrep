#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "earth/units.hpp"

namespace earth {
enum class PressureUnit : uint8_t { hpa, inhg };
static_assert(std::to_underlying(PressureUnit::hpa) == 0 &&
				  std::to_underlying(PressureUnit::inhg) == 1,
			  "UiSettings stores PressureUnit, its values must not change");

enum class AltimeterMode : uint8_t { qnh, qfe, std };

struct AltimeterSetting {
	struct Range {
		int32_t lowest, highest;
		size_t fewest_digits, most_digits;
	};

	PressureUnit unit;
	int32_t value;

	static constexpr Range valid_range(PressureUnit unit) {
		return unit == PressureUnit::inhg ? Range{2215, 3250, 4, 4}
										  : Range{750, 1099, 3, 4};
	}

	static constexpr std::optional<AltimeterSetting> parse(
		std::string_view draft, PressureUnit unit) {
		const Range allowed = valid_range(unit);
		if (draft.size() < allowed.fewest_digits ||
			draft.size() > allowed.most_digits || draft.front() == '0') {
			return std::nullopt;
		}
		int32_t value = 0;
		for (const char digit : draft) {
			if (digit < '0' || digit > '9') {
				return std::nullopt;
			}
			value = value * 10 + (digit - '0');
		}
		if (value < allowed.lowest || value > allowed.highest) {
			return std::nullopt;
		}
		return AltimeterSetting{unit, value};
	}

	static AltimeterSetting rounded_down(float hpa, PressureUnit unit);

	static AltimeterSetting standard(PressureUnit unit);

	AltimeterSetting in(PressureUnit target) const;

	constexpr float hpa() const {
		return unit == PressureUnit::inhg
				   ? to_hpa(static_cast<float>(value) / 100)
				   : static_cast<float>(value);
	}

	friend constexpr bool operator==(const AltimeterSetting&,
									 const AltimeterSetting&) = default;
};

std::optional<AltimeterSetting> suggested_setting(
	AltimeterMode mode, PressureUnit unit, float pressure_hpa,
	std::optional<float> gnss_msl_ft);

int32_t flight_level(float pressure_hpa);

float indicated_altitude_ft(float pressure_hpa, AltimeterSetting setting);
}
