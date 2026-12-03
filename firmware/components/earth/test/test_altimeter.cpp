#include <cstdint>
#include <initializer_list>
#include <optional>

#include "earth/altimeter.hpp"
#include "earth/isa.hpp"

#define CASE_TAG "[earth]"
#include "case.h"

namespace {
using earth::AltimeterMode;
using earth::AltimeterSetting;
using earth::PressureUnit;

constexpr bool parses(const char* draft, PressureUnit unit, int32_t value) {
	return AltimeterSetting::parse(draft, unit) ==
		   AltimeterSetting{unit, value};
}

constexpr bool rejects(const char* draft, PressureUnit unit) {
	return !AltimeterSetting::parse(draft, unit).has_value();
}

float pressure_at_ft(float altitude_ft, float qnh_hpa) {
	return qnh_hpa / earth::isa::sea_level_hpa *
		   earth::isa::pressure_hpa(altitude_ft / earth::feet_per_metre);
}
}

CASE(parse_hectopascals,
	 "An Altimeter setting in hPa has three or four digits, 750 to 1099, no "
	 "leading zero") {
	static_assert(parses("1018", PressureUnit::hpa, 1018));
	TEST_ASSERT_TRUE(parses("990", PressureUnit::hpa, 990));
	TEST_ASSERT_TRUE(parses("750", PressureUnit::hpa, 750));
	TEST_ASSERT_TRUE(parses("1099", PressureUnit::hpa, 1099));
	TEST_ASSERT_TRUE(rejects("749", PressureUnit::hpa));
	TEST_ASSERT_TRUE(rejects("1100", PressureUnit::hpa));
	TEST_ASSERT_TRUE(rejects("0990", PressureUnit::hpa));
	TEST_ASSERT_TRUE(rejects("99", PressureUnit::hpa));
	TEST_ASSERT_TRUE(rejects("10180", PressureUnit::hpa));
	TEST_ASSERT_TRUE(rejects("1O18", PressureUnit::hpa));
	TEST_ASSERT_TRUE(rejects("", PressureUnit::hpa));
}

CASE(parse_inches_of_mercury,
	 "An Altimeter setting in inHg has four digits, 22.15 to 32.50") {
	TEST_ASSERT_TRUE(parses("3006", PressureUnit::inhg, 3006));
	TEST_ASSERT_TRUE(parses("2215", PressureUnit::inhg, 2215));
	TEST_ASSERT_TRUE(parses("3250", PressureUnit::inhg, 3250));
	TEST_ASSERT_TRUE(rejects("2214", PressureUnit::inhg));
	TEST_ASSERT_TRUE(rejects("3251", PressureUnit::inhg));
	TEST_ASSERT_TRUE(rejects("300", PressureUnit::inhg));
	TEST_ASSERT_TRUE(rejects("0300", PressureUnit::inhg));
}

CASE(conversion,
	 "An Altimeter setting keeps its unit and value, another unit shows it "
	 "rounded to the nearest whole hPa or hundredth of an inHg, at most the "
	 "highest valid setting") {
	for (const AltimeterSetting setting :
		 {AltimeterSetting{PressureUnit::hpa, 750},
		  AltimeterSetting{PressureUnit::hpa, 1018},
		  AltimeterSetting{PressureUnit::inhg, 2215},
		  AltimeterSetting{PressureUnit::inhg, 3006}}) {
		TEST_ASSERT_TRUE(setting.in(setting.unit) == setting);
	}
	TEST_ASSERT_TRUE(
		(AltimeterSetting{PressureUnit::hpa, 1018}.in(PressureUnit::inhg)) ==
		(AltimeterSetting{PressureUnit::inhg, 3006}));
	TEST_ASSERT_TRUE(
		(AltimeterSetting{PressureUnit::hpa, 750}.in(PressureUnit::inhg)) ==
		(AltimeterSetting{PressureUnit::inhg, 2215}));
	TEST_ASSERT_TRUE(
		(AltimeterSetting{PressureUnit::inhg, 3006}.in(PressureUnit::hpa)) ==
		(AltimeterSetting{PressureUnit::hpa, 1018}));
	TEST_ASSERT_TRUE(
		(AltimeterSetting{PressureUnit::inhg, 2992}.in(PressureUnit::hpa)) ==
		(AltimeterSetting{PressureUnit::hpa, 1013}));
	TEST_ASSERT_TRUE(
		(AltimeterSetting{PressureUnit::inhg, 3250}.in(PressureUnit::hpa)) ==
		(AltimeterSetting{PressureUnit::hpa, 1099}));
}

CASE(standard, "STD is 1013 hPa or 29.92 inHg") {
	TEST_ASSERT_TRUE(AltimeterSetting::standard(PressureUnit::hpa) ==
					 (AltimeterSetting{PressureUnit::hpa, 1013}));
	TEST_ASSERT_TRUE(AltimeterSetting::standard(PressureUnit::inhg) ==
					 (AltimeterSetting{PressureUnit::inhg, 2992}));
	for (const PressureUnit unit : {PressureUnit::hpa, PressureUnit::inhg}) {
		TEST_ASSERT_TRUE(
			earth::suggested_setting(AltimeterMode::std, unit, 900, {}) ==
			AltimeterSetting::standard(unit));
	}
}

CASE(suggested_round_trip,
	 "A Suggested setting is the pressure rounded down to a whole hPa or a "
	 "hundredth of an inHg") {
	for (int32_t step_count = 0; step_count < 941; step_count++) {
		const float pressure = 751 + static_cast<float>(step_count) * 0.37f;
		for (const PressureUnit unit :
			 {PressureUnit::hpa, PressureUnit::inhg}) {
			const std::optional<AltimeterSetting> suggested =
				earth::suggested_setting(AltimeterMode::qfe, unit, pressure,
										 {});
			TEST_ASSERT_TRUE(suggested.has_value());
			const AltimeterSetting setting =
				suggested.value_or(AltimeterSetting{unit, 0});
			const float step =
				unit == PressureUnit::inhg ? earth::to_hpa(0.01f) : 1;
			TEST_ASSERT_TRUE(setting.hpa() <= pressure + 0.001f);
			TEST_ASSERT_TRUE(pressure - setting.hpa() < step);
		}
		const AltimeterSetting whole =
			AltimeterSetting::rounded_down(pressure, PressureUnit::hpa);
		TEST_ASSERT_TRUE(AltimeterSetting::rounded_down(
							 whole.hpa(), PressureUnit::hpa) == whole);
	}
}

CASE(suggested_qnh,
	 "QNH from the GNSS height makes the altimeter show that height") {
	const float pressure = pressure_at_ft(1500, 1020);
	TEST_ASSERT_FALSE(earth::suggested_setting(AltimeterMode::qnh,
											   PressureUnit::hpa, pressure, {})
						  .has_value());
	const AltimeterSetting qnh{PressureUnit::hpa, 1020};
	TEST_ASSERT_TRUE(earth::suggested_setting(AltimeterMode::qnh,
											  PressureUnit::hpa, pressure,
											  1500.0f) == qnh);
	TEST_ASSERT_FLOAT_WITHIN(1.0f, 1500,
							 earth::indicated_altitude_ft(pressure, qnh));
	TEST_ASSERT_TRUE(
		earth::suggested_setting(AltimeterMode::qnh, PressureUnit::inhg,
								 pressure_at_ft(1500, earth::to_hpa(30.06f)),
								 1500.0f) ==
		(AltimeterSetting{PressureUnit::inhg, 3006}));
}

CASE(suggested_out_of_range,
	 "A Suggested setting outside the valid range points to a bad sensor or "
	 "GNSS height") {
	for (const PressureUnit unit : {PressureUnit::hpa, PressureUnit::inhg}) {
		TEST_ASSERT_FALSE(earth::suggested_setting(AltimeterMode::qnh, unit,
												   earth::isa::sea_level_hpa,
												   5000.0f)
							  .has_value());
		TEST_ASSERT_FALSE(
			earth::suggested_setting(AltimeterMode::qnh, unit, 700, 0.0f)
				.has_value());
		TEST_ASSERT_FALSE(
			earth::suggested_setting(AltimeterMode::qfe, unit, 749, {})
				.has_value());
		TEST_ASSERT_FALSE(
			earth::suggested_setting(AltimeterMode::qfe, unit, 1110, {})
				.has_value());
		TEST_ASSERT_FALSE(
			earth::suggested_setting(AltimeterMode::qnh, unit, 300, 200000.0f)
				.has_value());
	}
}

CASE(qfe, "At QFE the altimeter shows zero on the aerodrome") {
	const float pressure = 932;
	const AltimeterSetting qfe =
		earth::suggested_setting(AltimeterMode::qfe, PressureUnit::hpa,
								 pressure, 3000.0f)
			.value_or(AltimeterSetting{PressureUnit::hpa, 0});
	TEST_ASSERT_FLOAT_WITHIN(0.01f, 0,
							 earth::indicated_altitude_ft(pressure, qfe));
}

CASE(qfe_alpine, "A glider on an aerodrome at 2000 m gets its QFE suggested") {
	const float pressure = 795.4f;
	TEST_ASSERT_FLOAT_WITHIN(25.0f, 2000,
							 earth::isa::pressure_altitude_m(pressure));
	TEST_ASSERT_TRUE(earth::suggested_setting(
						 AltimeterMode::qfe, PressureUnit::hpa, pressure, {}) ==
					 (AltimeterSetting{PressureUnit::hpa, 795}));
}

CASE(flight_level, "The Flight level is never below zero") {
	TEST_ASSERT_EQUAL_INT32(0, earth::flight_level(earth::isa::sea_level_hpa));
	TEST_ASSERT_EQUAL_INT32(0, earth::flight_level(1040));
	TEST_ASSERT_EQUAL_INT32(
		100, earth::flight_level(earth::isa::pressure_hpa(10000 * 0.3048f)));
	TEST_ASSERT_EQUAL_INT32(
		55, earth::flight_level(earth::isa::pressure_hpa(5520 * 0.3048f)));
}
