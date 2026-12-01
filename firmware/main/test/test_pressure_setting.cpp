#include "display/pressure_setting.hpp"

#define CASE_TAG "[settings]"
#include "case.h"

namespace {
using display::PressureUnit;
using display::pressure_setting::parse;

CASE(hectopascals,
	 "A setting in hPa has three or four digits, 850 to 1099, no leading "
	 "zero") {
	TEST_ASSERT_TRUE(parse("990", PressureUnit::hpa) == 990);
	TEST_ASSERT_TRUE(parse("1018", PressureUnit::hpa) == 1018);
	TEST_ASSERT_TRUE(parse("850", PressureUnit::hpa) == 850);
	TEST_ASSERT_TRUE(parse("1099", PressureUnit::hpa) == 1099);
	TEST_ASSERT_FALSE(parse("849", PressureUnit::hpa).has_value());
	TEST_ASSERT_FALSE(parse("1100", PressureUnit::hpa).has_value());
	TEST_ASSERT_FALSE(parse("0990", PressureUnit::hpa).has_value());
	TEST_ASSERT_FALSE(parse("99", PressureUnit::hpa).has_value());
	TEST_ASSERT_FALSE(parse("", PressureUnit::hpa).has_value());
}

CASE(inches_of_mercury, "A setting in inHg has four digits, 25.00 to 32.50") {
	TEST_ASSERT_TRUE(parse("3006", PressureUnit::inhg) == 3006);
	TEST_ASSERT_TRUE(parse("2500", PressureUnit::inhg) == 2500);
	TEST_ASSERT_TRUE(parse("3250", PressureUnit::inhg) == 3250);
	TEST_ASSERT_FALSE(parse("2499", PressureUnit::inhg).has_value());
	TEST_ASSERT_FALSE(parse("3251", PressureUnit::inhg).has_value());
	TEST_ASSERT_FALSE(parse("300", PressureUnit::inhg).has_value());
}
}

#ifndef ESP_PLATFORM
int main() {
	UNITY_BEGIN();
	RUN_TEST(hectopascals);
	RUN_TEST(inches_of_mercury);
	return UNITY_END();
}
#endif
