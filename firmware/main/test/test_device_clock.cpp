#include <cstdlib>
#include <ctime>

#include "display/device_clock.hpp"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

namespace {
// 2001-09-09 01:46:40 UTC, summer time in Berlin.
constexpr time_t kInstant = 1'000'000'000;

void shows_the_system_clock_before_any_time_sync() {
	setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
	tzset();
	const display::Clock clock = display::device_clock(kInstant);
	TEST_ASSERT_EQUAL(3, clock.hour);
	TEST_ASSERT_EQUAL(46, clock.minute);
	TEST_ASSERT_EQUAL_STRING("CEST", clock.zone_abbreviation);
}
}

int main() {
	UNITY_BEGIN();
	RUN_TEST(shows_the_system_clock_before_any_time_sync);
	return UNITY_END();
}
