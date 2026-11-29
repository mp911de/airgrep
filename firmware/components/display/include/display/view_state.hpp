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
#include "settings/settings_model.hpp"
#include "traffic/traffic_protocol.hpp"

namespace display {
using Offset = display_offset_t;

inline constexpr size_t kTailSamples = DISPLAY_TAIL_SAMPLES;

inline constexpr uint16_t ALTITUDE_FILTER_MAX_FT = 9999;

enum class RadarPosition : uint8_t { unknown, inside_ring, beyond_ring };

// One target as the display shows it, relative to the own ship. Bearing and
// track are relative to the own track, the radar is track up.
struct Target {
	char callsign[9]{};  // empty when unknown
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
	// Where it was, the newest second first. Empty for a target that shows no
	// track.
	uint8_t tail_count = 0;
	Offset tail[kTailSamples] = {};
	// A target at the ring boundary stays on its previous side.
	RadarPosition radar_position = RadarPosition::unknown;
	bool show_beyond_ring_marker = false;
	// Seconds until the conflict its level tells of begins, 0 once it has.
	std::optional<uint16_t> conflict_in_s;
};

// Installing is the last screen before the device restarts into its ROM. Off
// is black.
enum class Mode : uint8_t { starting, on, charger, installing, off };

// A component in the shipped image. The strings live as long as the program.
struct License {
	const char* component;
	const char* spdx_id;
	const char* text;
};

struct Zone {
	const char* iana_name;
	// From UTC at this moment, daylight saving time included.
	int16_t offset_min;
};

struct ViewState {
	UiSettings settings;
	Mode mode = Mode::on;
	const char* device_name = "";
	const char* version = "";
	uint32_t greeting_seed = 0;
	const char* device_id = "";
	uint8_t hour{};
	uint8_t minute{};
	const char* zone_abbreviation = "";
	// Automatic takes the zone from the position. Both are IANA names: the
	// zone in use, empty for UTC, and the zone the position lies in, empty
	// while none is detected.
	bool time_zone_automatic = true;
	const char* zone = "";
	const char* zone_detected = "";
	// Sorted by name. The display keeps what it is given until the next
	// ViewState.
	std::span<const Zone> zones;
	charger::BatteryStatus battery{};
	uint8_t battery_percent{};
	uint32_t health_bits = 0;
	std::optional<uint8_t> busiest_core_percent;
	// Traffic further above or below is not in the ViewState, unless it is in
	// conflict. 0 to ALTITUDE_FILTER_MAX_FT, 0 filters nothing.
	uint16_t altitude_filter_ft = 3000;
	// A display whose backlight cannot be dimmed shows no brightness rows, one
	// without a light sensor no automatic row.
	bool brightness_adjustable = false;
	bool light_sensor = false;
	adsbee::Fix fix{};
	uint8_t satellites{};
	adsbee::GnssSignalQuality gnss_signal_quality{};
	adsbee::GnssAntenna antenna{};
	bool alert{};
	// The sliders on the device own these two, the display only shows them.
	bool wifi_on{};
	bool muted{};
	const char* wifi_network{};
	const char* wifi_password{};
	// While it discharges.
	std::optional<uint16_t> battery_remaining_min{};
	// While it charges.
	std::optional<uint16_t> battery_to_full_min{};
	uint32_t own_address = settings::kNoAddress;
	const char* own_callsign = "";
	std::span<const Target> traffic;
	size_t traffic_inside = 0;
	std::span<const conflicts::Band> track_bands, altitude_bands, speed_bands;
	// Lives as long as the program. The display reads it once.
	std::span<const License> licenses;
};

// What a display asks the logic to do when the user interacts with it. The
// display changes nothing itself: the answer is a new ViewState.
struct Actions {
	void (*set_theme)(Theme theme) = [](Theme) {};
	void (*set_track_history)(bool on) = [](bool) {};
	void (*set_symbol_style)(SymbolStyle style) = [](SymbolStyle) {};
	void (*set_conflict_indicator)(bool on) = [](bool) {};
	void (*set_radar_range)(uint8_t range_nm) = [](uint8_t) {};
	void (*set_altitude_filter)(uint16_t feet) = [](uint16_t) {};
	void (*set_brightness_mode)(BrightnessMode mode) = [](BrightnessMode) {};
	// 1 to kBrightnessSteps, of the brightness mode in use.
	void (*set_brightness_step)(uint8_t step) = [](uint8_t) {};
	void (*set_time_zone_automatic)(bool on) = [](bool) {};
	// An IANA name of ViewState::zones, or an empty one for UTC. Ends
	// automatic.
	void (*set_time_zone)(const char* zone) = [](const char*) {};
	void (*set_muted)(traffic::TargetId target,
					  bool muted) = [](traffic::TargetId, bool) {};
	// settings::kNoAddress and an empty callsign remove what is stored.
	void (*set_own_ship)(uint32_t address) = [](uint32_t) {};
	void (*set_own_callsign)(const char* callsign) = [](const char*) {};
	// A touch landed on a touch zone.
	void (*click)() = [] {};
};
}
