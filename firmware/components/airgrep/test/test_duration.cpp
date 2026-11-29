#include "duration.hpp"

#define CASE_TAG "[duration]"
#include "case.h"

namespace {
const char* formatted(float hours) {
	static char text[16];
	format_hours_minutes(hours, text, sizeof text);
	return text;
}
}

CASE(rounding, "Hours format as HH:MM, half a minute rounds up") {
	TEST_ASSERT_EQUAL_STRING("06:37", formatted(6.61f));
	TEST_ASSERT_EQUAL_STRING("06:36", formatted(6.6f));
	TEST_ASSERT_EQUAL_STRING("00:08", formatted(0.125f));
	TEST_ASSERT_EQUAL_STRING("00:07", formatted(0.124f));
	TEST_ASSERT_EQUAL_STRING("00:00", formatted(0));
}

CASE(carry, "Rounding carries into the hour and hours widen past 99") {
	TEST_ASSERT_EQUAL_STRING("02:00", formatted(1.999f));
	TEST_ASSERT_EQUAL_STRING("192:18", formatted(192.3f));
}
