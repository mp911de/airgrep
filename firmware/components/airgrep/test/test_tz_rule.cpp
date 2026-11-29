#include <string>

#include "tz/tz_rule.hpp"

#define CASE_TAG "[tz]"
#include "case.h"

namespace {
constexpr char kBerlin[] = "CET-1CEST,M3.5.0,M10.5.0/3";
constexpr int64_t kJanuary15Noon = 1768478400, kJuly1Noon = 1782907200;
// 2026-03-29 01:00 UTC, the last Sunday of March.
constexpr int64_t kBerlinSummerBegins = 1774746000;

void assert_local(const char* rule, int64_t utc_s, int32_t east_s,
				  const char* abbreviation) {
	const tz::LocalTime local = tz::local_time(rule, utc_s);
	TEST_ASSERT_EQUAL_INT32(east_s, local.east_s);
	TEST_ASSERT_EQUAL_STRING(abbreviation,
							 std::string(local.abbreviation).c_str());
}
}

CASE(summer_time, "Daylight time begins at the change the rule names") {
	assert_local(kBerlin, kJanuary15Noon, 3600, "CET");
	assert_local(kBerlin, kJuly1Noon, 7200, "CEST");
	assert_local(kBerlin, kBerlinSummerBegins - 1, 3600, "CET");
	assert_local(kBerlin, kBerlinSummerBegins, 7200, "CEST");
}

CASE(southern, "South of the equator daylight time spans the new year") {
	constexpr char kSydney[] = "AEST-10AEDT,M10.1.0,M4.1.0/3";
	assert_local(kSydney, kJanuary15Noon, 39600, "AEDT");
	assert_local(kSydney, kJuly1Noon, 36000, "AEST");
}

CASE(quoted, "A quoted name and an offset in minutes") {
	assert_local("<+0545>-5:45", kJuly1Noon, 20700, "+0545");
	assert_local("", kJuly1Noon, 0, "UTC");
}
