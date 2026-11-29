#include "detection.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "earth/units.hpp"
#include "traffic/traffic_table.hpp"

namespace conflicts {

// Pressure altitude against pressure altitude where the target reports one,
// GNSS against GNSS otherwise. Mixing the two would be off by the weather.
// Nothing when neither pair is known.
std::optional<int32_t> relative_altitude_ft(
	const traffic::Target& target, std::optional<float> own_pressure_altitude_m,
	const adsbee::GnssPosition& own) {
	const std::optional<int64_t> own_ellipsoid_height_ft =
		own.ellipsoid_height_ft();
	int64_t apart = 0;
	if (target.baro_alt_valid && own_pressure_altitude_m &&
		std::isfinite(*own_pressure_altitude_m)) {
		apart =
			target.baro_alt_ft - std::llround(double{*own_pressure_altitude_m} *
											  earth::feet_per_metre);
	} else if (target.gnss_alt_valid && own_ellipsoid_height_ft) {
		apart = int64_t{target.gnss_alt_ft} - *own_ellipsoid_height_ft;
	} else {
		return std::nullopt;
	}
	return static_cast<int32_t>(
		std::clamp<int64_t>(apart, INT16_MIN, INT16_MAX));
}

std::optional<int32_t> ConflictInput::relative_altitude_ft(
	const traffic::Target& target, const adsbee::GnssPosition& own) const {
	return conflicts::relative_altitude_ft(
		target,
		has_pressure_altitude() ? std::optional(barometer.altitude_m)
								: std::nullopt,
		own);
}

bool ConflictInput::has_pressure_altitude() const {
	return barometer.status == Status::ok &&
		   state_usable(barometer.updated_us, now_us) &&
		   std::isfinite(barometer.altitude_m);
}

float ConflictInput::own_altitude_ft(const adsbee::Gnss& own) const {
	return has_pressure_altitude()
			   ? barometer.altitude_m * earth::feet_per_metre
			   : static_cast<float>(own.position.altitude_ft);
}

static bool matches_own_transponder(const traffic::Target& report,
									const adsbee::Gnss& own, float distance_nm,
									int32_t relative_altitude_ft, bool still) {
	constexpr float speed_tolerance_kt = 10, track_tolerance_deg = 20;
	return near_own_ship(distance_nm, relative_altitude_ft) &&
		   report.speed_valid &&
		   std::abs(static_cast<float>(report.speed_kt) -
					own.position.speed_kt) <= speed_tolerance_kt &&
		   (still ||
			(report.direction_valid &&
			 std::abs(std::remainder(report.track_deg - own.position.track_deg,
									 360.0f)) <= track_tolerance_deg));
}

namespace {
struct Evaluated {
	int32_t above_ft;
	traffic::Motion moves;
	bool still;
};

std::optional<Evaluated> evaluate(const ConflictInput& sources,
								  const adsbee::Gnss& own,
								  const traffic::Tracked& tracked) {
	const traffic::Target& report = tracked.target;
	if (!report.last_seen_us || report.address == sources.own_address) {
		return std::nullopt;
	}
	const std::optional<traffic::RelativePosition> position =
		traffic::relative_position(report, own.position.latitude,
								   own.position.longitude);
	if (!position || !std::isfinite(position->distance_nm) ||
		!std::isfinite(position->true_bearing_deg)) {
		return std::nullopt;
	}
	const std::optional<int32_t> above_ft =
		sources.relative_altitude_ft(report, own.position);
	if (!above_ft) {
		return std::nullopt;
	}
	const traffic::Motion moves = traffic::motion(tracked);
	const bool still =
		moves.speed_valid && moves.speed_kt < minimum_track_speed_kt;
	if (matches_own_transponder(report, own, position->distance_nm, *above_ft,
								still) ||
		!moves.speed_valid || !(moves.direction_valid || still)) {
		return std::nullopt;
	}
	return Evaluated{*above_ft, moves, still};
}
}

size_t ConflictInput::evaluated_targets(
	std::span<traffic::TargetId> out) const {
	const adsbee::Gnss& own = adsbee.gnss_at(now_us);
	if (own.position.fix == adsbee::Fix::none) {
		return 0;
	}
	size_t count = 0;
	for (const traffic::Tracked& tracked : traffic) {
		if (count == out.size()) {
			break;
		}
		if (evaluate(*this, own, tracked)) {
			out[count++] = {tracked.target.address, tracked.target.source};
		}
	}
	return count;
}

std::optional<size_t> Detector::detect(const ConflictInput& sources,
									   std::span<AlertingResult> results) {
	const adsbee::Gnss& own = sources.adsbee.gnss_at(sources.now_us);
	if (own.position.fix == adsbee::Fix::none) {
		return std::nullopt;
	}
	const barometer::StateData& barometer = sources.barometer;
	// The own vertical speed comes from two readings of the barometer this far
	// apart, in seconds. Closer ones are noise.
	constexpr float kClimbSpanS = 2.0f;
	if (!sources.has_pressure_altitude()) {
		reading_us_ = 0;
		climb_fpm_ = 0;
	} else if (!reading_us_) {
		reading_us_ = barometer.updated_us;
		reading_m_ = barometer.altitude_m;
	} else if (const float apart =
				   static_cast<float>(barometer.updated_us - reading_us_) /
				   1e6f;
			   apart >= kClimbSpanS) {
		climb_fpm_ = (barometer.altitude_m - reading_m_) *
					 earth::feet_per_metre * 60 / apart;
		reading_us_ = barometer.updated_us;
		reading_m_ = barometer.altitude_m;
	}
	// The traffic stands at its altitude against the own one, so the datum of
	// the own altitude does not matter.
	const conflicts::Flight self{
		.latitude_deg = own.position.latitude,
		.longitude_deg = own.position.longitude,
		.altitude_ft = sources.own_altitude_ft(own),
		.true_track_deg = own.position.track_deg,
		.groundspeed_kt = own.position.speed_kt,
		.vertical_fpm = climb_fpm_,
		.time_s = static_cast<double>(sources.adsbee.last_gnss_report_us) / 1e6,
	};
	std::array<conflicts::Flight, traffic::kListed> flights;
	std::array<conflicts::Conflict, traffic::kListed> conflicts;
	size_t count = 0;
	for (const traffic::Tracked& tracked : sources.traffic) {
		const traffic::Target& report = tracked.target;
		if (count == flights.size() || count == results.size()) {
			break;
		}
		const std::optional<Evaluated> evaluated =
			evaluate(sources, own, tracked);
		if (!evaluated) {
			continue;
		}
		const auto& [above_ft, moves, still] = *evaluated;
		results[count].target = {report.address, report.source};
		flights[count++] = {
			.id = uint64_t{report.address} << 8U |
				  static_cast<uint8_t>(report.source),
			.latitude_deg = report.latitude,
			.longitude_deg = report.longitude,
			.altitude_ft = self.altitude_ft + static_cast<float>(above_ft),
			.true_track_deg = still ? 0 : moves.track_deg,
			.groundspeed_kt = still ? 0 : moves.speed_kt,
			.vertical_fpm = moves.vertical_fpm,
			.time_s = static_cast<double>(report.last_seen_us) / 1e6,
		};
	}
	engine_.detect(self, std::span(flights).first(count),
				   std::span(conflicts).first(count));
	for (size_t i = 0; i < count; i++) {
		results[i].conflict = conflicts[i];
	}
	return count;
}

size_t Detector::bands(conflicts::Guide guide,
					   std::span<conflicts::Band> found) {
	const size_t count = engine_.bands(guide, found);
	const conflicts::Flight& own = engine_.own();
	float own_value = 0;
	switch (guide) {
		case conflicts::Guide::track:
			own_value = own.true_track_deg;
			break;
		case conflicts::Guide::ground_speed:
			own_value = own.groundspeed_kt;
			break;
		case conflicts::Guide::vertical_speed:
			own_value = own.vertical_fpm;
			break;
		case conflicts::Guide::altitude:
			own_value = own.altitude_ft;
			break;
	}
	for (conflicts::Band& band : found.first(count)) {
		band.from -= own_value;
		band.to -= own_value;
	}
	return count;
}

}
