#include "buzzer/buzzer_pattern.h"

#define CASE_TAG "[buzzer]"
#include "case.h"

CASE(frequency,
	 "Tone frequency defaults to 4 kHz and sweep ignores overrides") {
	const buzzer_scheme_t* scheme = buzzer_scheme_find("short");
	TEST_ASSERT_EQUAL_UINT(4000, buzzer_step_frequency(&scheme->steps[0], 0));
	TEST_ASSERT_EQUAL_UINT(4200,
						   buzzer_step_frequency(&scheme->steps[0], 4200));
	scheme = buzzer_scheme_find("sweep");
	TEST_ASSERT_EQUAL_UINT(3500,
						   buzzer_step_frequency(&scheme->steps[0], 4200));
	TEST_ASSERT_EQUAL_UINT(4500,
						   buzzer_step_frequency(&scheme->steps[10], 4200));
}

CASE(volume, "Volume is a percentage of the full duty, at most all of it") {
	TEST_ASSERT_EQUAL_UINT(512, buzzer_volume_duty(100, 512));
	TEST_ASSERT_EQUAL_UINT(204, buzzer_volume_duty(40, 512));
	TEST_ASSERT_EQUAL_UINT(0, buzzer_volume_duty(0, 512));
	TEST_ASSERT_EQUAL_UINT(512, buzzer_volume_duty(255, 512));
}
