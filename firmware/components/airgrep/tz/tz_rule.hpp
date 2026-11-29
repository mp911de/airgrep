#pragma once

#include <cstdint>
#include <string_view>

// The time a POSIX TZ rule of the time zone table gives at a moment. Hardware
// free. An empty rule is UTC.
namespace tz {
struct LocalTime {
	int32_t east_s;
	// Points into the rule.
	std::string_view abbreviation;
};

LocalTime local_time(std::string_view rule, int64_t utc_s);
}
