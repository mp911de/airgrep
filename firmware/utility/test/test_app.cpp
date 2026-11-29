#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <thread>

#include "800x480-touch/variant.hpp"
#include "app/airgrep.h"
#include "app/connection.hpp"
#include "app/display.h"
#include "check.hpp"
#include "device/emulator.hpp"
#include "device/fixtures.hpp"
#include "display/settings.hpp"
#include "display_loader.hpp"

namespace {
using check::eventually;
using namespace std::chrono_literals;

airgrep_display_getter_ptr get_display;
constexpr int64_t kUtcDay = 20'468;

void negotiates_the_display_abi() {
	CHECK(get_display(AIRGREP_DISPLAY_ABI + 1, sizeof(airgrep_display_api)) ==
		  nullptr);
	CHECK(get_display(AIRGREP_DISPLAY_ABI, sizeof(airgrep_display_api) - 1) ==
		  nullptr);
	const auto* api =
		get_display(AIRGREP_DISPLAY_ABI, sizeof(airgrep_display_api));
	CHECK(api != nullptr);
	if (api) {
		CHECK(api->width > 0 && api->height > 0);
		CHECK(api->follow && api->step && api->pixels && api->touch &&
			  api->muted && api->clicked && api->explained && api->load_zones &&
			  api->wait_for_conflicts);
	}
}

void configure_device(const display::UiSettings& settings) {
	auto flight = device::open_flight();
	device::Session session(*flight);
	session.erase_settings();
	session.write_settings(
		display::kSettingsKey,
		{reinterpret_cast<const uint8_t*>(&settings), sizeof settings});
}

bool shows_guidance_bands(const char* explanation) {
	const char* counts = std::strstr(explanation, "bands: track ");
	unsigned track = 0, altitude = 0, speed = 0;
	return counts &&
		   std::sscanf(counts, "bands: track %u  altitude %u  speed %u", &track,
					   &altitude, &speed) == 3 &&
		   (track || altitude || speed);
}

constexpr char kNoBands[] = "bands: track 0  altitude 0  speed 0";

void shows_the_device() {
	const auto* display =
		get_display(AIRGREP_DISPLAY_ABI, sizeof(airgrep_display_api));
	CHECK(display != nullptr);
	if (!display) {
		return;
	}
	CHECK_EQUAL(800, display->width);
	CHECK_EQUAL(480, display->height);

	display::UiSettings settings;
	settings.radar_range_nm = 16;
	settings.conflict_indicator = true;
	configure_device(settings);

	airgrep_connection* connection = airgrep_connect(AIRGREP_EMULATED);
	airgrep_set_day(connection, kUtcDay);
	airgrep_status status;
	CHECK(eventually([&] {
		airgrep_status_of(connection, &status);
		return status.phase == AIRGREP_CONNECTED;
	}));
	CHECK_EQUAL(static_cast<int>(AIRGREP_CONNECTED), status.phase);
	CHECK(status.readable);
	CHECK_EQUAL(std::string("Emulated"), status.board);
	CHECK_EQUAL(std::string("ON"), status.mode);
	CHECK_EQUAL(std::string("OK (0x0)"), status.health_names);

	auto run = [&](int ticks) {
		for (int i = 0; i < ticks; i++) {
			display->follow(connection, AIRGREP_EMULATED);
			display->step(16);
		}
	};
	airgrep_watch(connection, 100);
	CHECK(eventually([&] {
		run(1);
		airgrep_status_of(connection, &status);
		return status.pictures_read > 0 &&
			   std::strstr(display->explained(), "of 10 reports");
	}));
	CHECK(!display->muted());
	CHECK(std::strstr(display->explained(), "range 16 NM"));
	CHECK(std::strstr(display->explained(), "conflict indicator on"));
	CHECK(eventually([&] {
		run(1);
		return shows_guidance_bands(display->explained());
	}));

	display->follow(nullptr, nullptr);
	airgrep_watch(connection, 0);
	airgrep_disconnect(connection);
}

void shows_no_bands_without_the_switch() {
	configure_device({});
	const auto* display =
		get_display(AIRGREP_DISPLAY_ABI, sizeof(airgrep_display_api));
	CHECK(display != nullptr);
	if (!display) {
		return;
	}
	airgrep_connection* connection = airgrep_connect(AIRGREP_EMULATED);
	airgrep_set_day(connection, kUtcDay);
	airgrep_watch(connection, 20);
	airgrep_status status;
	const auto deadline = std::chrono::steady_clock::now() + 2s;
	do {
		display->follow(connection, AIRGREP_EMULATED);
		display->step(16);
		airgrep_status_of(connection, &status);
		std::this_thread::sleep_for(1ms);
	} while (status.pictures_read < 5 &&
			 std::chrono::steady_clock::now() < deadline);
	CHECK(status.pictures_read >= 5);
	for (int i = 0; i < 30; i++) {
		display->follow(connection, AIRGREP_EMULATED);
		display->step(16);
		std::this_thread::sleep_for(1ms);
	}
	const std::string explained = display->explained();
	CHECK(explained.find("conflict indicator off") != std::string::npos);
	CHECK(explained.find(kNoBands) != std::string::npos);
	airgrep_watch(connection, 0);
	airgrep_disconnect(connection);
}

// Berlin is a whole number of hours from UTC, so its minute is that of UTC.
void shows_the_time_before_the_gnss_knows_utc() {
	const auto* display =
		get_display(AIRGREP_DISPLAY_ABI, sizeof(airgrep_display_api));
	CHECK(display != nullptr);
	if (!display) {
		return;
	}
	const auto minute = [] {
		return static_cast<unsigned>(std::chrono::floor<std::chrono::minutes>(
										 std::chrono::system_clock::now())
										 .time_since_epoch()
										 .count() %
									 60);
	};
	display->load_zones(AIRGREP_TIME_ZONE_TABLE);
	airgrep_connection* connection =
		airgrep_connect_fixture("normal no-utc zone=Europe/Berlin");
	airgrep_watch(connection, 20);
	const auto before = minute();
	unsigned hour = 0, shown = 0;
	char zone[8]{};
	airgrep_status status;
	CHECK(eventually([&] {
		display->follow(connection, device::fixtures::kSerial);
		display->step(16);
		airgrep_status_of(connection, &status);
		const char* clock = std::strstr(display->explained(), "clock ");
		return status.pictures_read > 0 && clock &&
			   std::sscanf(clock, "clock %u:%u %7s", &hour, &shown, zone) == 3;
	}));
	CHECK(std::string_view(zone) == "CET" || std::string_view(zone) == "CEST");
	CHECK(shown == before || shown == minute());
	airgrep_watch(connection, 0);
	airgrep_disconnect(connection);
}
}

int main(int argc, char* const* argv) {
	const bool abi_only = argc == 3 && std::strcmp(argv[2], "--abi") == 0;
	if (argc != 2 && !abi_only) {
		std::printf("usage: %s display-library [--abi]\n", argv[0]);
		return 2;
	}
	std::string load_error;
	get_display = display_loader::load_getter(argv[1], load_error);
	if (!get_display) {
		(void)std::fprintf(stderr, "%s\n", load_error.c_str());
		return 1;
	}
	return abi_only
			   ? check::run({TEST(negotiates_the_display_abi)})
			   : check::run({TEST(shows_the_device),
							 TEST(shows_no_bands_without_the_switch),
							 TEST(shows_the_time_before_the_gnss_knows_utc)});
}
