#pragma once

namespace earth {
struct RangeBearing {
	float distance_nm;
	float initial_true_bearing_deg;
};

struct LatitudeLongitude {
	float latitude;
	float longitude;
};

RangeBearing great_circle(float ref_latitude, float ref_longitude,
						  float latitude, float longitude);

// Where great_circle from the reference finds this range and bearing.
LatitudeLongitude destination(float ref_latitude, float ref_longitude,
							  RangeBearing range_bearing);

LatitudeLongitude destination(float ref_latitude, float ref_longitude,
							  float north_nm, float east_nm);
}
