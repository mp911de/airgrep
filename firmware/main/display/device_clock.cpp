#include "device_clock.hpp"

#include <cstdint>

namespace display {
namespace {
char zone_abbreviation[8];
}

Clock device_clock(time_t now) {
	tm local{};
	localtime_r(&now, &local);
	(void)std::strftime(zone_abbreviation, sizeof zone_abbreviation, "%Z",
						&local);
	return {static_cast<uint8_t>(local.tm_hour),
			static_cast<uint8_t>(local.tm_min), zone_abbreviation};
}
}
