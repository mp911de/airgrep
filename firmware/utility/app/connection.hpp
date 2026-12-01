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
	std::shared_ptr<std::atomic<int64_t>> fixture_ms;
	remote::Connection::Open open;
	device::fixtures::Panel panel;
	remote::Connection connection;
	std::string data_text;
};

airgrep_connection* airgrep_connect_fixture(const char* name);
airgrep_connection* airgrep_reconnect_fixture(
	const airgrep_connection* connection);
void airgrep_fixture_pass(airgrep_connection* connection, uint32_t elapsed_ms);
// The device says the time of day and no date. utc_day is the day its time
// belongs to, counted from 1970-01-01. Without this call it is today.
void airgrep_set_day(airgrep_connection* connection, int64_t utc_day);
