#pragma once

#include <algorithm>
#include <charconv>
#include <optional>
#include <string_view>
#include <variant>

#include "app/display.h"
#include "device/fixtures.hpp"

namespace gestures {
struct Touch {
	enum Kind : uint8_t { tap, drag, hold } kind{};
	int32_t from_x{}, from_y{}, to_x{}, to_y{};
};
struct Wait {
	uint32_t display_ms{};
};
struct GnssReport {
	adsbee::Gnss gnss{};
};
struct DeviceTime {
	uint32_t elapsed_ms{};
};
// The device restarts.
struct Restart {};
using Step = std::variant<Touch, Wait, GnssReport, DeviceTime, Restart>;
constexpr uint32_t kGestureMs = 900, kDownMs = 100, kTapUpMs = 200,
				   kLockMs = 200, kArrivedMs = 500, kDragUpMs = 600;
// The first move alone passes the scroll lock of LVGL.
constexpr int32_t kLockStep = 17;

inline std::optional<Step> parse(std::string_view text) {
	if (text == "restart") {
		return Restart{};
	}
	enum : size_t { tap, drag, hold, wait, gnss, device };
	constexpr std::string_view kinds[] = {
		"tap:", "drag:", "hold:", "wait:", "gnss:", "device:"};
	const auto* name = std::ranges::find_if(
		kinds, [&](std::string_view name) { return text.starts_with(name); });
	if (name == std::end(kinds)) {
		return std::nullopt;
	}
	const auto kind = static_cast<size_t>(name - kinds);
	text.remove_prefix(name->size());
	if (kind == gnss) {
		try {
			return GnssReport{device::fixtures::gnss_of(text)};
		} catch (const device::Error&) {
			return std::nullopt;
		}
	}
	int32_t values[4]{};
	const bool lasts = kind == wait || kind == device;
	const size_t count = lasts ? 1 : kind == tap ? 2 : 4;
	for (size_t i = 0; i < count; i++) {
		const auto [end, error] =
			std::from_chars(text.data(), text.data() + text.size(), values[i]);
		const bool last = i == count - 1;
		if (error != std::errc{} ||
			(last ? end != text.data() + text.size()
				  : end == text.data() + text.size() || *end != ',')) {
			return std::nullopt;
		}
		text.remove_prefix(static_cast<size_t>(end - text.data()) + !last);
	}
	if (lasts) {
		const auto ms = static_cast<uint32_t>(std::max(values[0], 0));
		return kind == wait ? Step{Wait{ms}} : Step{DeviceTime{ms}};
	}
	if (kind == tap) {
		return Touch{Touch::tap, values[0], values[1], values[0], values[1]};
	}
	return Touch{kind == drag ? Touch::drag : Touch::hold, values[0], values[1],
				 values[2], values[3]};
}

inline void touch(const airgrep_display_api& display, const Touch& gesture,
				  uint32_t elapsed_ms) {
	if (elapsed_ms < kDownMs) {
		return;
	}
	const int32_t start_x =
		gesture.from_x +
		std::clamp(gesture.to_x - gesture.from_x, -kLockStep, kLockStep);
	const int32_t start_y =
		gesture.from_y +
		std::clamp(gesture.to_y - gesture.from_y, -kLockStep, kLockStep);
	const auto moved = static_cast<int32_t>(
		std::clamp(elapsed_ms, kLockMs, kArrivedMs) - kLockMs);
	const auto span = static_cast<int32_t>(kArrivedMs - kLockMs);
	const bool locked = elapsed_ms < kLockMs;
	const bool down =
		gesture.kind == Touch::hold ||
		elapsed_ms < (gesture.kind == Touch::tap ? kTapUpMs : kDragUpMs);
	display.touch(locked ? gesture.from_x
						 : start_x + (gesture.to_x - start_x) * moved / span,
				  locked ? gesture.from_y
						 : start_y + (gesture.to_y - start_y) * moved / span,
				  down);
}
}
