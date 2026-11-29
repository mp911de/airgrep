#include "system/power_mode.h"

#define CASE_TAG "[power]"
#include "case.h"

static const power_input_t yes = {true, true}, no = {true, false},
						   unread = {false, false};

CASE(modes, "Power mode follows the operating mode table") {
	TEST_ASSERT_EQUAL(POWER_MODE_CHARGER, power_mode_decode(no, yes));
	TEST_ASSERT_EQUAL(POWER_MODE_ON, power_mode_decode(yes, yes));
	TEST_ASSERT_EQUAL(POWER_MODE_ON, power_mode_decode(yes, no));
	TEST_ASSERT_EQUAL(POWER_MODE_OFF, power_mode_decode(no, no));
}

CASE(unread_inputs, "Power mode is unknown without the deciding input") {
	TEST_ASSERT_EQUAL(POWER_MODE_UNKNOWN, power_mode_decode(unread, yes));
	TEST_ASSERT_EQUAL(POWER_MODE_UNKNOWN, power_mode_decode(no, unread));
	TEST_ASSERT_EQUAL(POWER_MODE_ON, power_mode_decode(yes, unread));
}

CASE(chimes, "Entering ON says hello and only leaving ON says goodbye") {
	TEST_ASSERT_EQUAL_STRING(
		"startup", power_mode_chime(POWER_MODE_UNKNOWN, POWER_MODE_ON));
	TEST_ASSERT_EQUAL_STRING(
		"startup", power_mode_chime(POWER_MODE_CHARGER, POWER_MODE_ON));
	TEST_ASSERT_EQUAL_STRING(
		"shutdown", power_mode_chime(POWER_MODE_ON, POWER_MODE_CHARGER));
	TEST_ASSERT_EQUAL_STRING("shutdown",
							 power_mode_chime(POWER_MODE_ON, POWER_MODE_OFF));
	TEST_ASSERT_NULL(power_mode_chime(POWER_MODE_UNKNOWN, POWER_MODE_CHARGER));
	TEST_ASSERT_NULL(power_mode_chime(POWER_MODE_UNKNOWN, POWER_MODE_OFF));
	TEST_ASSERT_NULL(power_mode_chime(POWER_MODE_CHARGER, POWER_MODE_OFF));
	TEST_ASSERT_NULL(power_mode_chime(POWER_MODE_ON, POWER_MODE_ON));
}
