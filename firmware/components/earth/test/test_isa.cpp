#include <cmath>
#include <initializer_list>

#include "earth/isa.hpp"
#include "earth/units.hpp"

#define CASE_TAG "[earth]"
#include "case.h"

CASE(pressure_altitude,
	 "Pressure altitude uses standard sea level pressure and rejects "
	 "invalid pressure") {
	TEST_ASSERT_FLOAT_WITHIN(0.01f, 0,
							 earth::isa::pressure_altitude_m(1013.25f));
	TEST_ASSERT_FLOAT_WITHIN(1.0f, 1000,
							 earth::isa::pressure_altitude_m(898.746f));
	TEST_ASSERT_TRUE(std::isnan(earth::isa::pressure_altitude_m(0)));
	TEST_ASSERT_TRUE(std::isnan(earth::isa::pressure_altitude_m(-1)));
}

CASE(pressure,
	 "The pressure at a pressure altitude gives that pressure altitude back") {
	for (const float altitude_m : {-300.0f, 0.0f, 914.4f, 3000.0f, 11000.0f}) {
		TEST_ASSERT_FLOAT_WITHIN(0.05f, altitude_m,
								 earth::isa::pressure_altitude_m(
									 earth::isa::pressure_hpa(altitude_m)));
	}
}

CASE(indicated_altitude,
	 "An altimeter at the standard setting shows the pressure altitude, at a "
	 "higher setting it shows more") {
	TEST_ASSERT_FLOAT_WITHIN(
		0.01f, earth::isa::pressure_altitude_m(898.746f),
		earth::isa::indicated_altitude_m(898.746f, 1013.25f));
	TEST_ASSERT_FLOAT_WITHIN(0.01f, 0,
							 earth::isa::indicated_altitude_m(1018, 1018));
	// Near sea level one hPa is about 27 ft.
	TEST_ASSERT_FLOAT_WITHIN(
		1.0f, 270 * 0.3048f,
		earth::isa::indicated_altitude_m(1013.25f, 1023.25f));
	TEST_ASSERT_TRUE(std::isnan(earth::isa::indicated_altitude_m(900, 0)));
	TEST_ASSERT_TRUE(std::isnan(earth::isa::indicated_altitude_m(0, 1013.25f)));
}

CASE(altimeter_setting,
	 "The setting for an altitude makes the altimeter show that altitude") {
	for (const float altitude_m : {-100.0f, 0.0f, 716.3f, 2500.0f}) {
		for (const float pressure : {850.0f, 932.3f, 1013.25f}) {
			TEST_ASSERT_FLOAT_WITHIN(
				0.05f, altitude_m,
				earth::isa::indicated_altitude_m(
					pressure,
					earth::isa::altimeter_setting_hpa(pressure, altitude_m)));
		}
	}
	TEST_ASSERT_FLOAT_WITHIN(
		0.01f, 1013.25f,
		earth::isa::altimeter_setting_hpa(
			898.746f, earth::isa::pressure_altitude_m(898.746f)));
}

CASE(inches_of_mercury, "29.92 inHg is the standard setting of 1013.25 hPa") {
	TEST_ASSERT_FLOAT_WITHIN(0.005f, 29.92f, earth::to_inhg(1013.25f));
	TEST_ASSERT_FLOAT_WITHIN(0.05f, 1013.2f, earth::to_hpa(29.92f));
	TEST_ASSERT_FLOAT_WITHIN(0.001f, 30.06f,
							 earth::to_inhg(earth::to_hpa(30.06f)));
}
