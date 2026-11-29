#include <cstring>

#include "settings/settings_model.hpp"

#define CASE_TAG "[settings]"
#include "case.h"

namespace {
const char* shown(const settings::Settings& s, const char* name) {
	static char text[settings::kZoneSize];
	settings::format(s, *settings::find(name), text, sizeof text);
	return text;
}
}

CASE(limit, "A number field with a limit takes no more than that") {
	settings::Settings s = settings::defaults();
	TEST_ASSERT_TRUE(settings::assign(s, "altitude_filter_ft", "9999"));
	TEST_ASSERT_FALSE(settings::assign(s, "altitude_filter_ft", "10000"));
	TEST_ASSERT_EQUAL_UINT16(9999, s.altitude_filter_ft);
	TEST_ASSERT_FALSE(settings::assign(s, "look_ahead_min", "2"));
	TEST_ASSERT_TRUE(settings::assign(s, "altitude_filter_ft", "0"));
	TEST_ASSERT_EQUAL_STRING("0", shown(s, "altitude_filter_ft"));
}

CASE(number, "A number field takes what its size holds and nothing else") {
	settings::Settings s = settings::defaults();
	TEST_ASSERT_TRUE(settings::assign(s, "battery_mah", " 10000 "));
	TEST_ASSERT_EQUAL_UINT16(10000, s.battery_mah);
	TEST_ASSERT_TRUE(settings::assign(s, "battery_mah", "65535"));
	TEST_ASSERT_FALSE(settings::assign(s, "battery_mah", "65536"));
	TEST_ASSERT_FALSE(settings::assign(s, "battery_mah", "-1"));
	TEST_ASSERT_FALSE(settings::assign(s, "battery_mah", "5k"));
	TEST_ASSERT_FALSE(settings::assign(s, "battery_mah", ""));
	TEST_ASSERT_EQUAL_UINT16(65535, s.battery_mah);
	TEST_ASSERT_EQUAL_STRING("65535", shown(s, "battery_mah"));
	char text[3];
	TEST_ASSERT_EQUAL_UINT(
		2, settings::format(s, *settings::find("battery_mah"), text, 3));
	TEST_ASSERT_EQUAL_STRING("65", text);
}

CASE(address, "An address field takes up to six hex digits or NONE") {
	settings::Settings s = settings::defaults();
	TEST_ASSERT_EQUAL_STRING("NONE", shown(s, "own_address"));
	TEST_ASSERT_TRUE(settings::assign(s, "own_address", " 3d2a7f "));
	TEST_ASSERT_EQUAL_HEX32(0x3D2A7F, s.own_address);
	TEST_ASSERT_EQUAL_STRING("3D2A7F", shown(s, "own_address"));
	TEST_ASSERT_TRUE(settings::assign(s, "own_address", "1"));
	TEST_ASSERT_EQUAL_STRING("000001", shown(s, "own_address"));
	TEST_ASSERT_FALSE(settings::assign(s, "own_address", "1000000"));
	TEST_ASSERT_FALSE(settings::assign(s, "own_address", "3D2A7G"));
	TEST_ASSERT_FALSE(settings::assign(s, "own_address", ""));
	TEST_ASSERT_EQUAL_HEX32(1, s.own_address);
	TEST_ASSERT_TRUE(settings::assign(s, "own_address", "NONE"));
	TEST_ASSERT_EQUAL_HEX32(settings::kNoAddress, s.own_address);
}

CASE(boolean,
	 "Boolean fields accept on, off, true, false, 1, 0 and nothing else") {
	settings::Settings s = settings::defaults();
	TEST_ASSERT_TRUE(settings::assign(s, "tz_detect", " off "));
	TEST_ASSERT_EQUAL_UINT8(0, s.tz_detect);
	TEST_ASSERT_TRUE(settings::assign(s, "tz_detect", "true"));
	TEST_ASSERT_EQUAL_UINT8(1, s.tz_detect);
	TEST_ASSERT_TRUE(settings::assign(s, "tz_detect", "0"));
	TEST_ASSERT_FALSE(settings::assign(s, "tz_detect", "yes"));
	TEST_ASSERT_FALSE(settings::assign(s, "tz_detect", ""));
	TEST_ASSERT_EQUAL_STRING("OFF", shown(s, "tz_detect"));
	TEST_ASSERT_FALSE(settings::assign(s, "theme", "dark"));
	TEST_ASSERT_FALSE(settings::assign(s, "track_display", "off"));
	TEST_ASSERT_FALSE(settings::assign(s, "radar_range_nm", "8"));
}

CASE(assign,
	 "Assign trims text, enforces the field size and rejects unknown fields") {
	settings::Settings s = settings::defaults();
	TEST_ASSERT_TRUE(settings::assign(s, "zone", "  Europe/Berlin \n"));
	TEST_ASSERT_EQUAL_STRING("Europe/Berlin", s.zone);
	TEST_ASSERT_TRUE(settings::assign(s, "zone", ""));
	TEST_ASSERT_EQUAL_STRING("", s.zone);
	char long_value[settings::kZoneSize + 1];
	std::memset(long_value, 'x', sizeof long_value - 1);
	long_value[sizeof long_value - 1] = 0;
	TEST_ASSERT_FALSE(settings::assign(s, "zone", long_value));
	long_value[settings::kZoneSize - 1] = 0;
	TEST_ASSERT_TRUE(settings::assign(s, "zone", long_value));
	TEST_ASSERT_EQUAL_UINT(settings::kZoneSize - 1, std::strlen(s.zone));
	TEST_ASSERT_TRUE(settings::assign(s, "own_callsign", "DEABC"));
	TEST_ASSERT_FALSE(settings::assign(s, "own_callsign", "TOOLONG99"));
	TEST_ASSERT_EQUAL_STRING("DEABC", s.own_callsign);
	TEST_ASSERT_FALSE(settings::assign(s, "nope", "1"));
	TEST_ASSERT_FALSE(settings::assign(s, "zone", nullptr));
}

CASE(cut, "A text that does not fit is cut to the capacity") {
	const auto* zone = settings::find("zone");
	settings::Settings s = settings::defaults();
	std::strcpy(s.zone, "Etc/UTC");
	char text[8];
	TEST_ASSERT_EQUAL_UINT(7, settings::format(s, *zone, text, sizeof text));
	TEST_ASSERT_EQUAL_STRING("Etc/UTC", text);
	TEST_ASSERT_EQUAL_UINT(2, settings::format(s, *zone, text, 3));
	TEST_ASSERT_EQUAL_STRING("Et", text);
}

CASE(valid, "Valid settings hold what each field takes") {
	TEST_ASSERT_TRUE(settings::valid(settings::defaults()));
	auto with = [](auto change) {
		settings::Settings s = settings::defaults();
		change(s);
		return settings::valid(s);
	};
	TEST_ASSERT_TRUE(with([](settings::Settings& s) {
		s.own_address = 0xFFFFFF;
		s.altitude_filter_ft = settings::kMaxAltitudeFilterFt;
		s.tz_detect = 0;
	}));
	TEST_ASSERT_FALSE(with([](settings::Settings& s) { s.version = 2; }));
	TEST_ASSERT_FALSE(with([](settings::Settings& s) { s.tz_detect = 2; }));
	TEST_ASSERT_FALSE(
		with([](settings::Settings& s) { s.own_address = 0x1000000; }));
	TEST_ASSERT_FALSE(
		with([](settings::Settings& s) { s.altitude_filter_ft = 10000; }));
	TEST_ASSERT_FALSE(with([](settings::Settings& s) {
		std::memset(s.zone, 'x', sizeof s.zone);
	}));
	TEST_ASSERT_FALSE(with([](settings::Settings& s) {
		std::memset(s.own_callsign, 'X', sizeof s.own_callsign);
	}));
}
