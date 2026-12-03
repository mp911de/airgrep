#pragma once

namespace earth::isa {
inline constexpr float sea_level_hpa = 1013.25f;

float pressure_altitude_m(float pressure_hpa);

float pressure_hpa(float pressure_altitude_m);

float indicated_altitude_m(float pressure_hpa, float setting_hpa);

float altimeter_setting_hpa(float pressure_hpa, float indicated_altitude_m);
}
