#pragma once

#include <atomic>

#include "airgrep.h"
#include "device/fixtures.hpp"
#include "remote/connection.hpp"

struct airgrep_connection {
	explicit airgrep_connection(
		remote::Connection::Open open,
		std::shared_ptr<std::atomic<int64_t>> since_scene_ms = nullptr)
		: fixture_ms(std::move(since_scene_ms)),
		  open(std::move(open)),
		  connection(this->open) {}
	// How long the device of a fixture has run since its scene. None for
	// another device.
	std::shared_ptr<std::atomic<int64_t>> fixture_ms;
	remote::Connection::Open open;
	// A window on a computer has no backlight, a fixture says what its panel
	// has.
	device::fixtures::Panel panel;
	remote::Connection connection;
	std::string data_text;
};

// Starts talking to an emulated device in the state of a fixture. No fixture
// of that name shows as an ended connection with its reason.
airgrep_connection* airgrep_connect_fixture(const char* name);
// Starts talking again to the device of a fixture that restarted, which ended
// the connection: the same device with what it stored, as long past its scene.
airgrep_connection* airgrep_reconnect_fixture(
	const airgrep_connection* connection);
// Lets this much time pass on the device of a fixture: its own ship and its
// Targets fly on. A fixture has no clock of its own.
void airgrep_fixture_pass(airgrep_connection* connection, uint32_t elapsed_ms);
// The device says the time of day and no date. utc_day is the day its time
// belongs to, counted from 1970-01-01. Without this call it is today.
void airgrep_set_day(airgrep_connection* connection, int64_t utc_day);
