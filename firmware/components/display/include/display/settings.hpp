#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <string_view>

// What the user chose on a display with the user interface. A display stores
// the struct as one blob under the key of its variant, version first, and a
// host reads and writes the same bytes over USB. Layout changes follow the
// stored-format policy in settings/settings_model.hpp.
namespace display {
inline constexpr uint16_t kSettingsVersion = 1;

// The key of the settings blob of each display variant in NVS, and what names
// it to READ_SETTINGS and WRITE_SETTINGS. NVS takes 15 characters.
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

struct UiSettings {
	uint16_t version = kSettingsVersion;
	char language[3] = "en";
	Theme theme = Theme::light;
	bool track_history = true;
	SymbolStyle symbol_style = SymbolStyle::planes;
	bool conflict_indicator = false;
	uint8_t radar_range_nm = 4;
	BrightnessMode brightness_mode = BrightnessMode::automatic;
	// 1 to kBrightnessSteps, one step for each brightness mode.
	uint8_t brightness_step = kBrightnessSteps;
	uint8_t brightness_automatic_step = kBrightnessNeutralStep;
	uint8_t reserved = 0;

	// A display without a light sensor is set by hand, whatever mode is
	// stored.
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
		   step(settings.brightness_automatic_step) && !settings.reserved;
}
static_assert(is_valid(UiSettings{}));

inline std::optional<UiSettings> UiSettings::decode(
	std::span<const uint8_t> bytes) {
	// The ABI stores a bool as the byte 0 or 1, any other byte is no bool.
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
