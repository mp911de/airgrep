#include "device_clock.hpp"

#include <cstdint>

namespace display {
Clock device_clock(time_t now) {
	tm local{};
	localtime_r(&now, &local);
	Clock clock{static_cast<uint8_t>(local.tm_hour),
				static_cast<uint8_t>(local.tm_min)};
	(void)std::strftime(clock.zone_abbreviation, sizeof clock.zone_abbreviation,
						"%Z", &local);
	return clock;
}
}
