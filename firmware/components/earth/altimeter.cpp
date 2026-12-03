#include "earth/altimeter.hpp"

#include <algorithm>
#include <cmath>

#include "earth/isa.hpp"

namespace earth {
namespace {
std::optional<AltimeterSetting> suggested(float hpa, PressureUnit unit) {
	if (!std::isfinite(hpa)) {
		return std::nullopt;
	}
	const AltimeterSetting setting = AltimeterSetting::rounded_down(hpa, unit);
	const AltimeterSetting::Range allowed =
		AltimeterSetting::valid_range(setting.unit);
	if (setting.value < allowed.lowest || setting.value > allowed.highest) {
		return std::nullopt;
	}
	return setting;
}
}

AltimeterSetting AltimeterSetting::rounded_down(float hpa, PressureUnit unit) {
	return {unit, static_cast<int32_t>(std::floor(
					  unit == PressureUnit::inhg ? to_inhg(hpa) * 100 : hpa))};
}

AltimeterSetting AltimeterSetting::standard(PressureUnit unit) {
	return rounded_down(isa::sea_level_hpa, unit);
}

AltimeterSetting AltimeterSetting::in(PressureUnit target) const {
	if (target == unit) {
		return *this;
	}
	const long converted = std::lround(
		target == PressureUnit::inhg ? to_inhg(hpa()) * 100 : hpa());
	return {target, static_cast<int32_t>(std::min<long>(
						converted, valid_range(target).highest))};
}

std::optional<AltimeterSetting> suggested_setting(
	AltimeterMode mode, PressureUnit unit, float pressure_hpa,
	std::optional<float> gnss_msl_ft) {
	switch (mode) {
		case AltimeterMode::qnh:
			if (!gnss_msl_ft) {
				return std::nullopt;
			}
			return suggested(isa::altimeter_setting_hpa(
								 pressure_hpa, *gnss_msl_ft / feet_per_metre),
							 unit);
		case AltimeterMode::qfe:
			return suggested(pressure_hpa, unit);
		case AltimeterMode::std:
			break;
	}
	return AltimeterSetting::standard(unit);
}

int32_t flight_level(float pressure_hpa) {
	return static_cast<int32_t>(
		std::max(std::lround(isa::pressure_altitude_m(pressure_hpa) *
							 feet_per_metre / 100),
				 0L));
}

float indicated_altitude_ft(float pressure_hpa, AltimeterSetting setting) {
	return isa::indicated_altitude_m(pressure_hpa, setting.hpa()) *
		   feet_per_metre;
}
}
