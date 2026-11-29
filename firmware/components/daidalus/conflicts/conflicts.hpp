#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <optional>
#include <span>
#include <string_view>

#include "conflicts/conflicts.h"

namespace conflicts {
enum class Level : uint8_t {
	other = CONFLICT_LEVEL_OTHER,
	proximate = CONFLICT_LEVEL_PROXIMATE,
	advisory = CONFLICT_LEVEL_ADVISORY,
	alert = CONFLICT_LEVEL_ALERT
};

constexpr bool in_conflict(Level level) { return level != Level::other; }

// An aircraft at one moment. All flights of one step share the datum of the
// altitude, whichever it is.
struct Flight {
	// Names the aircraft from step to step, so an alert holds while it clears.
	uint64_t id = 0;
	double latitude_deg = 0, longitude_deg = 0;
	float altitude_ft = 0;
	float true_track_deg = 0;
	float groundspeed_kt = 0;
	float vertical_fpm = 0;
	// When this was true, on a clock that all flights share.
	double time_s = 0;

	bool is_finite() const {
		return std::isfinite(latitude_deg) && std::isfinite(longitude_deg) &&
			   std::isfinite(altitude_ft) && std::isfinite(groundspeed_kt) &&
			   std::isfinite(true_track_deg) && std::isfinite(vertical_fpm) &&
			   std::isfinite(time_s);
	}
};

struct Conflict {
	Level level = Level::other;
	// Seconds until it begins, 0 once it has.
	std::optional<uint16_t> within_s;
	bool enters_corrective_volume = false;
};

enum class Guide : uint8_t { track, ground_speed, vertical_speed, altitude };

enum class BandRegion : uint8_t { preventive, corrective, warning, recovery };

// A stretch of what the own ship can change, track, ground speed or altitude,
// that leads into a conflict. from lies below to.
struct Band {
	float from = 0, to = 0;
	BandRegion region = BandRegion::preventive;
};

inline constexpr float kLookAheadS = 180;
inline constexpr float kWellClearNm = 0.66f;
inline constexpr int32_t kWellClearFt = 450;

// The own ship flies straight at a Target that stays where it is. True when
// the own ship can lose well clear to it within the look-ahead. An own ground
// speed that is not finite counts as 0 kt. An unknown relative altitude counts
// as 0 ft.
inline bool can_lose_well_clear_to_target_at_rest(
	float distance_nm, float own_groundspeed_kt,
	std::optional<int32_t> relative_altitude_ft) {
	const float own_distance_nm =
		std::isfinite(own_groundspeed_kt) && own_groundspeed_kt > 0
			? own_groundspeed_kt * kLookAheadS / 3600
			: 0;
	return distance_nm <= own_distance_nm + kWellClearNm &&
		   std::abs(int64_t{relative_altitude_ft.value_or(0)}) <= kWellClearFt;
}
inline constexpr size_t kMaxAlertTargets = 100, kMaxBandTargets = 25;
inline constexpr float kSpeedBandSpanKt = 50, kAltitudeBandSpanFt = 2000;

class ConflictEngine {
   public:
	ConflictEngine();
	ConflictEngine(const ConflictEngine&) = delete;
	ConflictEngine& operator=(const ConflictEngine&) = delete;
	ConflictEngine(ConflictEngine&&) = delete;
	ConflictEngine& operator=(ConflictEngine&&) = delete;
	~ConflictEngine();
	void detect(const Flight& own, std::span<const Flight> traffic,
				std::span<Conflict> results);
	// The Bands of one Guide for the step that detect() saw last, against the
	// kMaxBandTargets soonest flights: degrees true, knots, feet per minute or
	// feet.
	size_t bands(Guide guide, std::span<Band> results);
	const Flight& own() const { return own_; }
	// A step that fails says no conflict and no Band, and the engine starts
	// anew. How often that happened.
	uint32_t failures() const { return failures_; }
	using Error = std::array<char, 96>;
	// The DAIDALUS error or the exception of the last failure, empty before.
	const Error& error() const { return error_; }

   private:
	struct Engine;
	void keep_error(std::string_view message);
	std::unique_ptr<Engine> alerting_;
	// A second one for the Bands: it sees fewer flights than the first, and
	// meets those of a step when a Band of that step is asked for.
	std::unique_ptr<Engine> banding_;
	Flight own_;
	std::array<Flight, kMaxBandTargets> band_traffic_;
	size_t band_traffic_count_ = 0;
	bool band_traffic_loaded_ = false;
	uint32_t failures_ = 0;
	Error error_{};
};
}
