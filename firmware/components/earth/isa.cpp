#include "earth/isa.hpp"

#include <cmath>

namespace earth::isa {
namespace {
constexpr float sea_level_k = 288.15f;
constexpr float lapse_k_per_m = 0.0065f;
constexpr float gas_constant = 8.31446f;
constexpr float gravity = 9.80665f;
constexpr float molar_mass_air = 0.0289644f;
constexpr float exponent =
	gas_constant * lapse_k_per_m / (gravity * molar_mass_air);
constexpr float scale_m = sea_level_k / lapse_k_per_m;
}

float pressure_altitude_m(float pressure_hpa) {
	return indicated_altitude_m(pressure_hpa, sea_level_hpa);
}

float pressure_hpa(float pressure_altitude_m) {
	return sea_level_hpa *
		   std::pow(1 - pressure_altitude_m / scale_m, 1 / exponent);
}

float indicated_altitude_m(float pressure_hpa, float setting_hpa) {
	if (pressure_hpa <= 0 || setting_hpa <= 0) {
		return NAN;
	}
	return scale_m * (1 - std::pow(pressure_hpa / setting_hpa, exponent));
}

float altimeter_setting_hpa(float pressure_hpa, float indicated_altitude_m) {
	return pressure_hpa /
		   std::pow(1 - indicated_altitude_m / scale_m, 1 / exponent);
}
}
