#pragma once

#include <cstddef>
#include <span>

namespace device::maneuvers {

struct Maneuver {
	const char* callsign;
	unsigned char adsbee_emitter_category;
	double track_deg;
	double speed_kt;
	double turn_dps, turn_from_s, turn_to_s;
	double aimed_s;
	double height_above_own_at_meeting_ft, rate_fpm;
};

inline constexpr double kOwnKt = 90, kLegS = 120, kTurnS = 60,
						kEncounterS = kLegS + kTurnS;
inline constexpr double kMeetingFromLegStartS = 90;

std::span<const Maneuver> all();
size_t flown(long encounter);

struct State {
	double east_nm, north_nm, track_deg, speed_kt, turn_dps;
	double relative_altitude_ft, rate_fpm;
};

State own(double seconds);
State target(double seconds);
}
