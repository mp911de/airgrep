#pragma once

#include <cstdint>

#include "display/settings.hpp"

// Waveshare 4.3inch Capacitive Touch LCD, 24-bit RGB, GT911 with five touch
// points.
namespace display {
inline constexpr int32_t WIDTH = 800;
inline constexpr int32_t HEIGHT = 480;
inline constexpr const char* kSettingsKey = kSettingsKeys[0];
}
