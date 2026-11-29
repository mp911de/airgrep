#include <cstring>
#include <string>

#include "adsbee/adsbee_protocol.hpp"

#define CASE_TAG "[adsbee]"
#include "case.h"

CASE(crc, "CSBEE CRC covers the trailing comma and accepts unpadded hex") {
	TEST_ASSERT_TRUE(adsbee::valid_csbee("#A:ABC,DEF4", 11));
	TEST_ASSERT_TRUE(adsbee::valid_csbee("#S:2,1,e252", 11));
	TEST_ASSERT_TRUE(adsbee::valid_csbee("#S:7,562", 8));
	TEST_ASSERT_FALSE(adsbee::valid_csbee("#A:ABD,DEF4", 11));
	TEST_ASSERT_FALSE(adsbee::valid_csbee("#A:ABC,F4DE", 11));
	TEST_ASSERT_FALSE(adsbee::valid_csbee("#A:ABC,", 7));
	TEST_ASSERT_FALSE(adsbee::valid_csbee("#A:ABC,DEF4x", 12));
	TEST_ASSERT_FALSE(adsbee::valid_csbee("OK", 2));
}

CASE(m10_crc, "AIRGREP M10 frames use the same checksum validator as CSBee") {
	const char* mon =
		"#M10:33:MON:00:01/01:0,0,1,2,1,0,50,4000,0,0,100,0,100,E6DB";
	const char* short_crc = "#M10:1:WARN:00:01/01:5,72B";
	const char* old_format =
		"#M10:33:MON:00:01/01:0,0,1,2,1,0,50,4000,0,0,100,0,100*BF08";
	TEST_ASSERT_TRUE(adsbee::valid_csbee(mon, std::strlen(mon)));
	TEST_ASSERT_TRUE(adsbee::valid_csbee(short_crc, std::strlen(short_crc)));
	TEST_ASSERT_FALSE(adsbee::valid_csbee(old_format, std::strlen(old_format)));
	TEST_ASSERT_FALSE(adsbee::valid_csbee("#M10:1:WARN:00:01/01:6,72B",
										  std::strlen(short_crc)));
}

CASE(reply,
	 "AT replies retain all lines and refuse overflow without partial append") {
	adsbee::Reply reply;
	TEST_ASSERT_TRUE(reply.append("Part Code: test", 15));
	TEST_ASSERT_TRUE(reply.append("ESP32 Disabled", 14));
	TEST_ASSERT_EQUAL_STRING("Part Code: test\nESP32 Disabled\n", reply.text);
	TEST_ASSERT_FALSE(reply.append("x", sizeof reply.text));
	TEST_ASSERT_EQUAL_STRING("Part Code: test\nESP32 Disabled\n", reply.text);
}

CASE(full_reply, "A full reply rejects further lines without overflowing") {
	adsbee::Reply reply;
	char full[2046];
	std::memset(full, 'x', sizeof full);
	TEST_ASSERT_TRUE(reply.append(full, sizeof full));
	TEST_ASSERT_EQUAL_UINT(2047, reply.length);
	TEST_ASSERT_FALSE(reply.append("x", 1));
	TEST_ASSERT_FALSE(reply.append("", 0));
	TEST_ASSERT_EQUAL_UINT(2047, reply.length);
}

CASE(command,
	 "AT commands must be non-empty, fit the buffer and carry no line break") {
	TEST_ASSERT_TRUE(adsbee::acceptable_command("AT+DEVICE_INFO?", 16));
	TEST_ASSERT_FALSE(adsbee::acceptable_command("AT+DEVICE_INFO?", 15));
	TEST_ASSERT_FALSE(adsbee::acceptable_command("", 16));
	TEST_ASSERT_FALSE(adsbee::acceptable_command(nullptr, 16));
	TEST_ASSERT_FALSE(adsbee::acceptable_command("AT\n", 16));
	TEST_ASSERT_FALSE(adsbee::acceptable_command("AT\r", 16));
}

CASE(gnss_full, "GNSS frame decodes every field in order") {
	const char* frame =
		"#GNSS:1,2,3,11,50.500000,-8.250000,1234,-107,87,271.5,0.90,080000,"
		"1762588800123,2,1,1,47,24,5,4,3,2,10,12,11,13,1,ENABLED,EGNOS,2,-312,"
		"45,MAX-M10S,ROM SPG 5.10 (7b202e),00000A00,OK,521D";
	adsbee::Gnss g;
	TEST_ASSERT_TRUE(adsbee::valid_csbee(frame, std::strlen(frame)));
	TEST_ASSERT_TRUE(adsbee::decode_gnss(frame, std::strlen(frame), g));
	TEST_ASSERT_TRUE(g.position.fix == adsbee::Fix::fix_3d);
	TEST_ASSERT_EQUAL_INT(2, g.quality);
	TEST_ASSERT_EQUAL_INT(11, g.satellites_used);
	TEST_ASSERT_FLOAT_WITHIN(0.000001f, 50.5f, g.position.latitude);
	TEST_ASSERT_FLOAT_WITHIN(0.000001f, -8.25f, g.position.longitude);
	TEST_ASSERT_EQUAL_INT32(1234, g.position.altitude_ft);
	TEST_ASSERT_EQUAL_INT32(-107, g.position.geoid_separation_ft.value_or(0));
	TEST_ASSERT_FLOAT_WITHIN(0.01f, 87, g.position.speed_kt);
	TEST_ASSERT_FLOAT_WITHIN(0.01f, 271.5f, g.position.track_deg);
	TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.9f, g.hdop);
	TEST_ASSERT_TRUE(g.utc_known);
	TEST_ASSERT_EQUAL_UINT(8, g.utc_hour);
	TEST_ASSERT_EQUAL_UINT(0, g.utc_minute);
	TEST_ASSERT_EQUAL_UINT(0, g.utc_second);
	TEST_ASSERT_EQUAL_UINT64(1762588800123ULL, g.epoch_ms);
	TEST_ASSERT_EQUAL_INT(2, g.antenna);
	TEST_ASSERT_EQUAL_INT(1, g.antenna_power);
	TEST_ASSERT_EQUAL_INT(1, g.jamming);
	TEST_ASSERT_EQUAL_INT(47, g.max_cno_dbhz);
	TEST_ASSERT_EQUAL_INT(24, g.seen);
	TEST_ASSERT_EQUAL_INT(1, g.unhealthy);
	TEST_ASSERT_EQUAL_STRING("ENABLED", g.sbas_mode);
	TEST_ASSERT_EQUAL_STRING("EGNOS", g.sbas_system);
	TEST_ASSERT_EQUAL_INT(2, g.sbas_satellites);
	TEST_ASSERT_TRUE(g.sbas_corrections);
	TEST_ASSERT_EQUAL_INT32(-312, g.prc_cm);
	TEST_ASSERT_EQUAL_INT32(45, g.ic_cm);
	TEST_ASSERT_EQUAL_STRING("MAX-M10S", g.module);
	TEST_ASSERT_EQUAL_STRING("ROM SPG 5.10 (7b202e)", g.software);
	TEST_ASSERT_EQUAL_STRING("00000A00", g.hardware);
	TEST_ASSERT_TRUE(g.bbr);
}

CASE(gnss_empty,
	 "GNSS frame with empty fields reports unknowns and rejects wrong shapes") {
	const std::string frame = "#GNSS:0,0,,0," + std::string(32, ',') + "7431";
	adsbee::Gnss g;
	TEST_ASSERT_TRUE(adsbee::valid_csbee(frame.data(), frame.size()));
	TEST_ASSERT_TRUE(adsbee::decode_gnss(frame.data(), frame.size(), g));
	TEST_ASSERT_TRUE(g.position.fix == adsbee::Fix::none);
	TEST_ASSERT_FALSE(g.position.geoid_separation_ft);
	TEST_ASSERT_EQUAL_INT(0, g.quality);
	TEST_ASSERT_FLOAT_WITHIN(0.001f, -1, g.hdop);
	TEST_ASSERT_FALSE(g.utc_known);
	TEST_ASSERT_EQUAL_UINT64(0, g.epoch_ms);
	TEST_ASSERT_EQUAL_INT(-1, g.antenna);
	TEST_ASSERT_EQUAL_INT(-1, g.seen);
	TEST_ASSERT_EQUAL_STRING("", g.sbas_mode);
	TEST_ASSERT_FALSE(g.sbas_corrections);
	TEST_ASSERT_FALSE(g.bbr);
	const char* without_mode_and_separation =
		"#GNSS:0,0,0,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,2695";
	TEST_ASSERT_FALSE(adsbee::decode_gnss(
		without_mode_and_separation, std::strlen(without_mode_and_separation),
		g));
	TEST_ASSERT_FALSE(adsbee::decode_gnss("#GNSS:0,0,2695", 14, g));
	TEST_ASSERT_FALSE(adsbee::decode_gnss("#M10:1:WARN:00:01/01:5,72B", 26, g));
}

CASE(position_fields,
	 "GNSS accepts a zero position and rejects malformed fixes") {
	const std::string valid = "#GNSS:1,0,,0,0.000000,0.000000,0,107,0,0.0" +
							  std::string(27, ',') + "8043";
	adsbee::Gnss g;
	TEST_ASSERT_TRUE(adsbee::valid_csbee(valid.data(), valid.size()));
	TEST_ASSERT_TRUE(adsbee::decode_gnss(valid.data(), valid.size(), g));
	TEST_ASSERT_TRUE(g.position.fix != adsbee::Fix::none);
	TEST_ASSERT_EQUAL_FLOAT(0, g.position.latitude);
	TEST_ASSERT_EQUAL_INT32(107, g.position.geoid_separation_ft.value_or(0));
	for (const char* invalid :
		 {"", "0x", "nan", "inf", "1e500", "1e-80", "90.000001", "-91"}) {
		std::string frame = valid;
		frame.replace(frame.find("0.000000"), 8, invalid);
		TEST_ASSERT_FALSE(adsbee::decode_gnss(frame.data(), frame.size(), g));
	}
	std::string frame = valid;
	frame.insert(frame.find("1,") + 1, "junk");
	TEST_ASSERT_FALSE(adsbee::decode_gnss(frame.data(), frame.size(), g));
}

CASE(gnss_mode,
	 "GNSS fix is 3D only when GSA reports 3D, and the geoid separation is "
	 "signed or absent") {
	adsbee::Gnss g;
	auto decode = [&](const char* fix, const char* mode, const char* geoid) {
		const std::string position =
			*fix == '1' ? std::string("50.500000,-8.250000,1234,") + geoid +
							  ",87,271.5"
						: std::string(5, ',');
		const std::string frame = std::string("#GNSS:") + fix + ",1," + mode +
								  ",6," + position + std::string(27, ',') +
								  "ABCD";
		return adsbee::decode_gnss(frame.data(), frame.size(), g);
	};
	TEST_ASSERT_TRUE(decode("1", "3", "157"));
	TEST_ASSERT_TRUE(g.position.fix == adsbee::Fix::fix_3d);
	TEST_ASSERT_EQUAL_INT32(157, g.position.geoid_separation_ft.value_or(0));
	TEST_ASSERT_TRUE(decode("1", "3", "-32"));
	TEST_ASSERT_EQUAL_INT32(-32, g.position.geoid_separation_ft.value_or(0));
	TEST_ASSERT_TRUE(decode("1", "2", ""));
	TEST_ASSERT_TRUE(g.position.fix == adsbee::Fix::fix_2d);
	TEST_ASSERT_FALSE(g.position.geoid_separation_ft);
	TEST_ASSERT_TRUE(decode("1", "", "157"));
	TEST_ASSERT_TRUE(g.position.fix == adsbee::Fix::fix_2d);
	TEST_ASSERT_TRUE(decode("1", "1", "157"));
	TEST_ASSERT_TRUE(g.position.fix == adsbee::Fix::fix_2d);
	TEST_ASSERT_TRUE(decode("0", "3", ""));
	TEST_ASSERT_TRUE(g.position.fix == adsbee::Fix::none);
	TEST_ASSERT_FALSE(decode("1", "4", ""));
	TEST_ASSERT_FALSE(decode("1", "0", ""));
	TEST_ASSERT_FALSE(decode("1", "3", "1.5"));
}

CASE(ellipsoid_height,
	 "Own GNSS height above the ellipsoid needs a fix and a geoid separation") {
	adsbee::GnssPosition own{.fix = adsbee::Fix::fix_3d, .altitude_ft = 3000};
	TEST_ASSERT_FALSE(own.ellipsoid_height_ft());
	own.geoid_separation_ft = 157;
	TEST_ASSERT_EQUAL_INT64(3157, own.ellipsoid_height_ft().value_or(0));
	own.geoid_separation_ft = -98;
	TEST_ASSERT_EQUAL_INT64(2902, own.ellipsoid_height_ft().value_or(0));
	own.fix = adsbee::Fix::none;
	TEST_ASSERT_FALSE(own.ellipsoid_height_ft());
}

CASE(fix_age, "Own position expires five seconds after the last GNSS report") {
	adsbee::StateData state;
	state.last_gnss_report.position.fix = adsbee::Fix::fix_3d;
	TEST_ASSERT_TRUE(state.gnss_at(1).position.fix == adsbee::Fix::none);
	state.last_gnss_report_us = 1234;
	for (auto fix :
		 {adsbee::Fix::none, adsbee::Fix::fix_2d, adsbee::Fix::fix_3d}) {
		state.last_gnss_report.position.fix = fix;
		TEST_ASSERT_TRUE(state.gnss_at(5001234).position.fix == fix);
		state.updated_us = 5001235;
		TEST_ASSERT_TRUE(state.gnss_at(5001235).position.fix ==
						 adsbee::Fix::none);
	}
	state.last_gnss_report_us = 5001236;
	TEST_ASSERT_TRUE(state.gnss_at(5001236).position.fix ==
					 adsbee::Fix::fix_3d);
}

CASE(lifecycle,
	 "ADSBee waits for new RX after charger mode and every power cycle") {
	adsbee::Link link;
	link.received(1100000);
	TEST_ASSERT_FALSE(link.permits_tx(1100000));
	link.set_powered(true, 2000000);
	TEST_ASSERT_FALSE(link.permits_tx(2000000));
	link.received(1900000);
	TEST_ASSERT_FALSE(link.permits_tx(2000000));
	link.received(2100000);
	TEST_ASSERT_TRUE(link.permits_tx(2100000));
	link.set_powered(false, 2200000);
	TEST_ASSERT_FALSE(link.permits_tx(2200000));
	link.set_powered(true, 2300000);
	TEST_ASSERT_FALSE(link.permits_tx(2300000));
	link.received(2100000);
	TEST_ASSERT_FALSE(link.permits_tx(2300000));
	link.received(2400000);
	TEST_ASSERT_TRUE(link.permits_tx(2400000));
}

CASE(rx_timeout,
	 "ADSBee RX liveness expires and recovers without active probes") {
	adsbee::Link link;
	link.set_powered(true, 1000000);
	link.received(1100000);
	TEST_ASSERT_TRUE(link.permits_tx(4100000));
	TEST_ASSERT_FALSE(link.permits_tx(4100001));
	link.received(4200000);
	TEST_ASSERT_TRUE(link.permits_tx(4200000));
}

CASE(repeated_power, "A repeated power-on keeps the RX already seen") {
	adsbee::Link link;
	link.set_powered(true, 1000000);
	link.received(1100000);
	link.set_powered(true, 1200000);
	TEST_ASSERT_TRUE(link.permits_tx(1200000));
}
