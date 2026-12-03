#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <string_view>

#include "earth/altimeter.hpp"

namespace display {
inline constexpr uint16_t kSettingsVersion = 1;

inline constexpr const char* kSettingsKeys[] = {"800x480-touch",
												"rpi-1280x720"};
static_assert(std::ranges::all_of(kSettingsKeys, [](std::string_view key) {
	return key.size() <= 15;
}));

inline constexpr uint8_t RANGES_NM[] = {2, 4, 8, 16, 32};

inline constexpr uint8_t kBrightnessSteps = 10;

inline constexpr uint8_t kBrightnessNeutralStep = 5;

enum class Theme : uint8_t { light, dark };
enum class SymbolStyle : uint8_t { planes, simple };
enum class BrightnessMode : uint8_t { manual, automatic };
using earth::PressureUnit;

struct UiSettings {
	uint16_t version = kSettingsVersion;
	char language[3] = "en";
	Theme theme = Theme::light;
	bool track_history = true;
	SymbolStyle symbol_style = SymbolStyle::planes;
	bool conflict_indicator = false;
	uint8_t radar_range_nm = 4;
	BrightnessMode brightness_mode = BrightnessMode::automatic;
	uint8_t brightness_step = kBrightnessSteps;
	uint8_t brightness_automatic_step = kBrightnessNeutralStep;
	PressureUnit pressure_unit = PressureUnit::hpa;

	constexpr BrightnessMode brightness_mode_in_use(bool light_sensor) const {
		return light_sensor ? brightness_mode : BrightnessMode::manual;
	}

	constexpr uint8_t& brightness_step_in_use(bool light_sensor) {
		return brightness_mode_in_use(light_sensor) == BrightnessMode::automatic
				   ? brightness_automatic_step
				   : brightness_step;
	}

	constexpr const uint8_t& brightness_step_in_use(bool light_sensor) const {
		return brightness_mode_in_use(light_sensor) == BrightnessMode::automatic
				   ? brightness_automatic_step
				   : brightness_step;
	}

	static std::optional<UiSettings> decode(std::span<const uint8_t> bytes);

	bool operator==(const UiSettings&) const = default;
};

constexpr bool is_valid(const UiSettings& settings) {
	const auto letter = [](char c) { return c >= 'a' && c <= 'z'; };
	const auto step = [](uint8_t s) { return s >= 1 && s <= kBrightnessSteps; };
	return settings.version == kSettingsVersion &&
		   letter(settings.language[0]) && letter(settings.language[1]) &&
		   !settings.language[2] && settings.theme <= Theme::dark &&
		   settings.symbol_style <= SymbolStyle::simple &&
		   std::ranges::contains(RANGES_NM, settings.radar_range_nm) &&
		   settings.brightness_mode <= BrightnessMode::automatic &&
		   step(settings.brightness_step) &&
		   step(settings.brightness_automatic_step) &&
		   settings.pressure_unit <= PressureUnit::inhg;
}
static_assert(is_valid(UiSettings{}));

inline std::optional<UiSettings> UiSettings::decode(
	std::span<const uint8_t> bytes) {
	const auto flag = [&](size_t offset) { return bytes[offset] <= 1; };
	UiSettings settings;
	if (bytes.size() != sizeof settings ||
		!flag(offsetof(UiSettings, track_history)) ||
		!flag(offsetof(UiSettings, conflict_indicator))) {
		return std::nullopt;
	}
	std::memcpy(&settings, bytes.data(), sizeof settings);
	if (!is_valid(settings)) {
		return std::nullopt;
	}
	return settings;
}
}
