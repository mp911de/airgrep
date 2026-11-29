#pragma once

#include <cstdint>

namespace earth {
// The geoid separation is the height of mean sea level above the WGS84
// ellipsoid, negative where mean sea level lies below it.
constexpr int64_t ellipsoid_height_ft(int32_t msl_altitude_ft,
									  int32_t geoid_separation_ft) {
	return int64_t{msl_altitude_ft} + geoid_separation_ft;
}
}
