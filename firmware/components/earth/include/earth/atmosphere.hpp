#pragma once

namespace earth {
inline constexpr float standard_setting_hpa = 1013.25f;
inline constexpr float hpa_per_inhg = 33.8639f;

float pressure_altitude_m(float pressure_hpa);

float pressure_hpa(float pressure_altitude_m);

float indicated_altitude_m(float pressure_hpa, float setting_hpa);

float altimeter_setting_hpa(float pressure_hpa, float indicated_altitude_m);

constexpr float to_inhg(float hpa) { return hpa / hpa_per_inhg; }

constexpr float to_hpa(float inhg) { return inhg * hpa_per_inhg; }
}
