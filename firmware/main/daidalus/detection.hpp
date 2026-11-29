#pragma once

#include <optional>
#include <span>

#include "adsbee/adsbee_protocol.hpp"
#include "baro/bmp580_i2c.hpp"
#include "conflicts/conflicts.hpp"
#include "settings/settings_model.hpp"
#include "traffic/traffic_protocol.hpp"

namespace conflicts {
struct AlertingResult {
	traffic::TargetId target{};
	conflicts::Conflict conflict;
};

std::optional<int32_t> relative_altitude_ft(
	const traffic::Target& target, std::optional<float> own_pressure_altitude_m,
	const adsbee::GnssPosition& own);

struct ConflictInput {
	const adsbee::StateData& adsbee;
	std::span<const traffic::Tracked> traffic;
	const barometer::StateData& barometer;
	int64_t now_us;
	uint32_t own_address = settings::kNoAddress;

	bool has_pressure_altitude() const;
	float own_altitude_ft(const adsbee::Gnss& own) const;
	std::optional<int32_t> relative_altitude_ft(
		const traffic::Target& target, const adsbee::GnssPosition& own) const;
	// The Targets Detector::detect evaluates, in the order of traffic.
	size_t evaluated_targets(std::span<traffic::TargetId> out) const;
};

constexpr bool near_own_ship(float distance_nm, int32_t relative_altitude_ft) {
	return distance_nm <= 0.1f && relative_altitude_ft >= -200 &&
		   relative_altitude_ft <= 200;
}

inline constexpr int16_t minimum_track_speed_kt = 5;

// Keep the detector across updates for alert hysteresis and climb rate.
class Detector {
   public:
	std::optional<size_t> detect(const ConflictInput& sources,
								 std::span<AlertingResult> results);
	// The Bands of one Guide against the own ship of the last detect(), as a
	// display shows them: degrees to the right of the own track, feet above
	// the own altitude, knots above the own ground speed.
	size_t bands(conflicts::Guide guide, std::span<conflicts::Band> found);
	uint32_t engine_failures() const { return engine_.failures(); }
	const conflicts::ConflictEngine::Error& engine_error() const {
		return engine_.error();
	}

   private:
	conflicts::ConflictEngine engine_;
	int64_t reading_us_ = 0;
	float reading_m_ = 0;
	float climb_fpm_ = 0;
};
}
