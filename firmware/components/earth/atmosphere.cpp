#include "earth/atmosphere.hpp"

#include <cmath>

namespace earth {
namespace isa {
constexpr float sea_level_hpa = 1013.25f;
constexpr float sea_level_k = 288.15f;
constexpr float lapse_k_per_m = 0.0065f;
constexpr float gas_constant = 8.31446f;      // J / (mol K)
constexpr float gravity = 9.80665f;           // m / s^2
constexpr float molar_mass_air = 0.0289644f;  // kg / mol
constexpr float exponent =
	gas_constant * lapse_k_per_m / (gravity * molar_mass_air);
constexpr float scale_m = sea_level_k / lapse_k_per_m;
}

float pressure_altitude_m(float pressure_hpa) {
	if (pressure_hpa <= 0) {
		return NAN;
	}
	return isa::scale_m *
		   (1 - std::pow(pressure_hpa / isa::sea_level_hpa, isa::exponent));
}

float pressure_hpa(float pressure_altitude_m) {
	return isa::sea_level_hpa *
		   std::pow(1 - pressure_altitude_m / isa::scale_m, 1 / isa::exponent);
}
}
