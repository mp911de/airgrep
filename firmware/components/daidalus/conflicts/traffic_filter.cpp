#include "conflicts/traffic_filter.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "conflicts/limits.hpp"
#include "earth/great_circle.hpp"

namespace conflicts {
namespace {

float time_to_attention_s(const Flight& own, const Flight& flight) {
	const float apart_nm =
		earth::great_circle(static_cast<float>(own.latitude_deg),
							static_cast<float>(own.longitude_deg),
							static_cast<float>(flight.latitude_deg),
							static_cast<float>(flight.longitude_deg))
			.distance_nm -
		kWellClearNm;
	const float apart_ft =
		std::fabs(flight.altitude_ft - own.altitude_ft) - kWellClearFt;
	const float closing_kt =
		own.groundspeed_kt + kSpeedBandSpanKt + flight.groundspeed_kt;
	const float closing_fpm =
		kMaxVerticalSpeedFpm + std::fabs(flight.vertical_fpm);
	return std::max(
		{0.0f, apart_nm / closing_kt * 3600, apart_ft / closing_fpm * 60});
}
}

size_t filter_traffic(const Flight& own, std::span<const Flight> traffic,
					  std::span<uint16_t> alert_targets) {
	if (!own.is_finite()) {
		return 0;
	}
	std::array<float, kMaxAlertTargets> times_s{};
	const size_t capacity = std::min(alert_targets.size(), times_s.size());
	size_t count = 0;
	for (size_t i = 0; i < traffic.size() && i <= UINT16_MAX; i++) {
		if (!traffic[i].is_finite()) {
			continue;
		}
		const float time_s = time_to_attention_s(own, traffic[i]);
		if (!(time_s <= kLookAheadS)) {
			continue;
		}
		size_t slot = count;
		while (slot > 0 && times_s[slot - 1] > time_s) {
			slot--;
		}
		if (slot == capacity) {
			continue;
		}
		for (size_t later = std::min(count, capacity - 1); later > slot;
			 later--) {
			times_s[later] = times_s[later - 1];
			alert_targets[later] = alert_targets[later - 1];
		}
		times_s[slot] = time_s;
		alert_targets[slot] = static_cast<uint16_t>(i);
		count = std::min(count + 1, capacity);
	}
	return count;
}
}
