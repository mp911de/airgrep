#include "earth/great_circle.hpp"

#include <cmath>

#include "earth/units.hpp"

namespace earth {
constexpr float kEarthRadiusNm = 3440.065f;

RangeBearing great_circle(float ref_latitude, float ref_longitude,
						  float latitude, float longitude) {
	const float lat1 = ref_latitude * radians_per_degree<float>;
	const float lat2 = latitude * radians_per_degree<float>;
	const float dlat = lat2 - lat1;
	const float dlon = (longitude - ref_longitude) * radians_per_degree<float>;
	const float a = std::sin(dlat / 2) * std::sin(dlat / 2) +
					std::cos(lat1) * std::cos(lat2) * std::sin(dlon / 2) *
						std::sin(dlon / 2);
	const float distance_nm =
		2 * std::atan2(std::sqrt(a), std::sqrt(1 - a)) * kEarthRadiusNm;
	const float y = std::sin(dlon) * std::cos(lat2);
	const float x = std::cos(lat1) * std::sin(lat2) -
					std::sin(lat1) * std::cos(lat2) * std::cos(dlon);
	float bearing_deg = std::atan2(y, x) / radians_per_degree<float>;
	if (bearing_deg < 0) {
		bearing_deg += 360;
	}
	return {distance_nm, bearing_deg};
}

LatitudeLongitude destination(float ref_latitude, float ref_longitude,
							  RangeBearing range_bearing) {
	const float lat1 = ref_latitude * radians_per_degree<float>;
	const float angle = range_bearing.distance_nm / kEarthRadiusNm;
	const float bearing =
		range_bearing.initial_true_bearing_deg * radians_per_degree<float>;
	const float lat2 =
		std::asin(std::sin(lat1) * std::cos(angle) +
				  std::cos(lat1) * std::sin(angle) * std::cos(bearing));
	const float dlon =
		std::atan2(std::sin(bearing) * std::sin(angle) * std::cos(lat1),
				   std::cos(angle) - std::sin(lat1) * std::sin(lat2));
	return {lat2 / radians_per_degree<float>,
			ref_longitude + dlon / radians_per_degree<float>};
}

LatitudeLongitude destination(float ref_latitude, float ref_longitude,
							  float north_nm, float east_nm) {
	return destination(
		ref_latitude, ref_longitude,
		{std::hypot(north_nm, east_nm),
		 std::atan2(east_nm, north_nm) / radians_per_degree<float>});
}
}
