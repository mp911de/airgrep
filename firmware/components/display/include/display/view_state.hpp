#pragma once

#include <cstdint>
#include <iterator>
#include <optional>
#include <span>

#include "adsbee/adsbee_protocol.hpp"
#include "charger/bq25798_i2c.hpp"
#include "conflicts/conflicts.hpp"
#include "display/offset.h"
#include "display/settings.hpp"
#include "earth/altimeter.hpp"
#include "settings/settings_model.hpp"
#include "traffic/traffic_protocol.hpp"

namespace display {
using Offset = display_offset_t;

inline constexpr size_t kTailSamples = DISPLAY_TAIL_SAMPLES;

inline constexpr uint16_t ALTITUDE_FILTER_MAX_FT = 9999;

enum class RadarPosition : uint8_t { unknown, inside_ring, beyond_ring };

struct Target {
	char callsign[9]{};
	uint32_t address{};
	traffic::Source source{};
	traffic::TargetKind kind{};
	conflicts::Level level{};
	bool muted{};
	bool track_valid{};
	std::optional<int16_t> relative_altitude_hundreds_ft;
	traffic::VerticalTrend vertical_trend{};
	uint16_t bearing_deg{};
	uint16_t track_deg{};
	float distance_nm{};
	bool own_ship_candidate{};
	// It moves and shows where it goes if it keeps its speed and its turn. To
	// the right is a positive turn.
	bool predicted = false;
	uint16_t speed_kt = 0;
	float turn_dps = 0;
	uint8_t tail_count = 0;
	Offset tail[kTailSamples] = {};
	RadarPosition radar_position = RadarPosition::unknown;
	bool show_beyond_ring_marker = false;
	std::optional<uint16_t> conflict_in_s;
};

enum class Mode : uint8_t { starting, on, charger, installing, off };

struct License {
	const char* component;
	const char* spdx_id;
	const char* text;
};

struct Zone {
	const char* iana_name;
	int16_t offset_min;
};

struct OwnShip {
	uint32_t address = settings::kNoAddress;
	const char* callsign = "";
};

struct Clock {
	uint8_t hour = 0, minute = 0;
	char zone_abbreviation[8] = {};

	bool operator==(const Clock&) const = default;
};

struct TimeZones {
	bool automatic = true;
	const char* in_use = "";
	const char* detected = "";
	std::span<const Zone> zones;
};

struct Battery {
	charger::BatteryStatus status{};
	uint8_t percent{};
	std::optional<uint16_t> remaining_min;
	std::optional<uint16_t> to_full_min;
};

struct Health {
	uint32_t bits = 0;
	std::optional<uint8_t> busiest_core_percent;
};

struct Gnss {
	adsbee::Fix fix{};
	uint8_t satellites{};
	adsbee::GnssSignalQuality signal_quality{};
	adsbee::GnssAntenna antenna{};
	// Above mean sea level, with a 3D fix only.
	std::optional<int32_t> msl_ft;
};

// The setting is kept as the pilot entered it, in the unit entered. It is
// converted to another unit for display only, so switching units never
// changes it.
struct Altimeter {
	earth::AltimeterMode mode = earth::AltimeterMode::std;
	std::optional<earth::AltimeterSetting> setting;

	bool operator==(const Altimeter&) const = default;
};

struct Wifi {
	bool on{};
	const char* network = "";
	const char* password = "";
};

struct Backlight {
	bool adjustable = false;
	bool light_sensor = false;
};

struct Device {
	const char* name = "";
	const char* version = "";
	const char* id = "";
};

struct Traffic {
	std::span<const Target> targets;
	size_t inside = 0;
	bool alert{};
	std::span<const conflicts::Band> track_bands, altitude_bands, speed_bands;
};

struct ViewState {
	UiSettings settings;
	Mode mode = Mode::on;
	Device device;
	uint32_t greeting_seed = 0;
	Clock clock;
	TimeZones time_zones;
	Battery battery;
	Health health;
	Gnss gnss;
	std::optional<float> pressure_hpa;
	Altimeter altimeter;
	Backlight backlight;
	Wifi wifi;
	bool muted{};
	uint16_t altitude_filter_ft = 3000;
	OwnShip own_ship;
	Traffic traffic;
	// Lives as long as the program. The display reads it once.
	std::span<const License> licenses;
};

struct Actions {
	void (*set_theme)(Theme theme) = [](Theme) {};
	void (*set_track_history)(bool on) = [](bool) {};
	void (*set_symbol_style)(SymbolStyle style) = [](SymbolStyle) {};
	void (*set_conflict_indicator)(bool on) = [](bool) {};
	void (*set_radar_range)(uint8_t range_nm) = [](uint8_t) {};
	void (*set_altitude_filter)(uint16_t feet) = [](uint16_t) {};
	void (*set_brightness_mode)(BrightnessMode mode) = [](BrightnessMode) {};
	void (*set_brightness_step)(uint8_t step) = [](uint8_t) {};
	void (*set_pressure_unit)(PressureUnit unit) = [](PressureUnit) {};
	void (*set_time_zone_automatic)(bool on) = [](bool) {};
	void (*set_time_zone)(const char* zone) = [](const char*) {};
	void (*set_muted)(traffic::TargetId target,
					  bool muted) = [](traffic::TargetId, bool) {};
	void (*set_own_ship)(uint32_t address) = [](uint32_t) {};
	void (*set_own_callsign)(const char* callsign) = [](const char*) {};
	void (*set_altimeter)(Altimeter altimeter) = [](Altimeter) {};
	void (*click)() = [] {};
};
}
