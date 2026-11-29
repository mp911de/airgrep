#include "earth/great_circle.hpp"

#define CASE_TAG "[earth]"
#include "case.h"

CASE(great_circle, "Distance and initial bearing from 53.1 N 7.0 E") {
	const auto found = earth::great_circle(53.1f, 7.0f, 53.16792f, 7.40039f);
	TEST_ASSERT_FLOAT_WITHIN(0.05f, 14.99f, found.distance_nm);
	TEST_ASSERT_FLOAT_WITHIN(0.2f, 74.05f, found.initial_true_bearing_deg);
}

CASE(destination, "great_circle finds the range and bearing of a destination") {
	const auto [latitude, longitude] =
		earth::destination(50.03f, 8.57f, {6.0f, 190.0f});
	const auto found = earth::great_circle(50.03f, 8.57f, latitude, longitude);
	TEST_ASSERT_FLOAT_WITHIN(0.001f, 6.0f, found.distance_nm);
	TEST_ASSERT_FLOAT_WITHIN(0.01f, 190.0f, found.initial_true_bearing_deg);
}
