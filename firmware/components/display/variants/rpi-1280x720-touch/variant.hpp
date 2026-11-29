#pragma once

#include <cstdint>

#include "display/settings.hpp"

// Raspberry Pi Touch Display 2, 5 inch: 720x1280 over MIPI DSI, turned to
// landscape, GT911 touch.
namespace display {
inline constexpr int32_t WIDTH = 1280;
inline constexpr int32_t HEIGHT = 720;
inline constexpr const char* kSettingsKey = kSettingsKeys[1];
}
