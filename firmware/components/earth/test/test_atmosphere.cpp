#include <cmath>
#include <initializer_list>

#include "earth/atmosphere.hpp"

#define CASE_TAG "[earth]"
#include "case.h"

CASE(pressure_altitude,
	 "Pressure altitude uses standard sea level pressure and rejects "
	 "invalid pressure") {
	TEST_ASSERT_FLOAT_WITHIN(0.01f, 0, earth::pressure_altitude_m(1013.25f));
	TEST_ASSERT_FLOAT_WITHIN(1.0f, 1000, earth::pressure_altitude_m(898.746f));
	TEST_ASSERT_TRUE(std::isnan(earth::pressure_altitude_m(0)));
	TEST_ASSERT_TRUE(std::isnan(earth::pressure_altitude_m(-1)));
}

CASE(pressure,
	 "The pressure at a pressure altitude gives that pressure altitude back") {
	for (const float altitude_m : {-300.0f, 0.0f, 914.4f, 3000.0f, 11000.0f}) {
		TEST_ASSERT_FLOAT_WITHIN(
			0.05f, altitude_m,
			earth::pressure_altitude_m(earth::pressure_hpa(altitude_m)));
	}
}
