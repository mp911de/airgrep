#pragma once

#include <numbers>

namespace earth {
inline constexpr double metres_per_foot = 0.3048;
inline constexpr double metres_per_nautical_mile = 1852.0;
inline constexpr double metres_per_second_per_knot =
	metres_per_nautical_mile / 3600.0;
inline constexpr float feet_per_metre =
	static_cast<float>(1.0 / metres_per_foot);
inline constexpr float knots_per_mps =
	static_cast<float>(1.0 / metres_per_second_per_knot);
inline constexpr double metres_per_second_per_fpm = metres_per_foot / 60.0;
inline constexpr float hpa_per_inhg = 33.8639f;
template <typename T>
inline constexpr T radians_per_degree =
	static_cast<T>(std::numbers::pi / 180.0);

constexpr float to_inhg(float hpa) { return hpa / hpa_per_inhg; }

constexpr float to_hpa(float inhg) { return inhg * hpa_per_inhg; }
}
