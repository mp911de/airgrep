#pragma once

#include <cstdint>
#include <string_view>

namespace tz {
struct LocalTime {
	int32_t east_s;
	// Points into the rule.
	std::string_view abbreviation;
};

LocalTime local_time(std::string_view rule, int64_t utc_s);
}
