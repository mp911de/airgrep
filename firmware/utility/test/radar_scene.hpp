#pragma once

#include <cstdint>

#include "widgets/radar/radar_sizes.h"

// The radar of Home on the display a test is built for: the stage left of the
// traffic table and below the header. The outer ring keeps its margin to the
// top and the bottom, the inner ring is half of it.
namespace scene {
template <typename Value>
constexpr Value on(Value at_800x480, Value at_1280x720) {
	return AIRGREP_UI_COMPILE_TARGET == AIRGREP_UI_TARGET_TOUCH_800X480
			   ? at_800x480
			   : at_1280x720;
}

constexpr int32_t px(int32_t points) { return points * P2 / 2; }

constexpr float length_px(float points) {
	return points * static_cast<float>(P2) / 2;
}

inline constexpr int32_t kWidthPx = STAGE_WIDTH - TRAFFIC_WIDTH;
inline constexpr int32_t kHeightPx = STAGE_HEIGHT - TOUCH;
inline constexpr int32_t kCenterX = kWidthPx / 2, kCenterY = kHeightPx / 2;
inline constexpr int32_t kOuterPx = kHeightPx / 2 - RADAR_OUTER_RING_MARGIN_PX;
inline constexpr int32_t kInnerPx = kOuterPx / 2;
}
