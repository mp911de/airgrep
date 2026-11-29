#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "app/airgrep.h"
#include "app/connection.hpp"
#include "app/display.h"
#include "device/fixtures.hpp"
#include "display_loader.hpp"
#include "gestures.hpp"

namespace {
using namespace std::chrono_literals;
using gestures::kGestureMs;

constexpr uint32_t kStepMs = 10;
// Display time for the screen to come to rest: transitions and the radar. It
// ends in the bright half of the alert blink.
constexpr uint32_t kSettleMs = 2500, kSettleAfterGesturesMs = 300;
// How long a device that restarted shows its Startup screen.
constexpr uint32_t kStartupMs = 2000;
constexpr uint64_t kPicturesBeforeSettling = 3;
// The picture being read at a change may hold what was before it.
constexpr uint64_t kPicturesAfterChange = 2;
constexpr uint32_t kConflictsWithinMs = 5000;

// The day of the time of day the fixtures say, in winter as the design.
constexpr std::chrono::sys_days kDay =
	std::chrono::year{2026} / std::chrono::January / 15;

int fail(const char* what) {
	(void)std::fprintf(stderr, "%s\n", what);
	return 1;
}

bool write(const char* path, const airgrep_display_api& display) {
	std::ofstream file(path, std::ios::binary);
	file.write(reinterpret_cast<const char*>(display.pixels()),
			   std::streamsize{display.width} * display.height * 4);
	file.close();
	return file.good();
}
}

int main(int argc, char* const* argv) {
	bool startup = false;
	bool installing = false;
	const char* frames_path = nullptr;
	std::chrono::sys_days day = kDay;
	std::vector<gestures::Step> steps;
	bool understood = argc >= 4;
	for (int i = 4; understood && i < argc; i++) {
		const std::string_view option = argv[i];
		if (option == "--startup") {
			startup = true;
		} else if (option == "--installing") {
			installing = true;
		} else if (option == "--frames" && i + 1 < argc) {
			frames_path = argv[++i];
		} else if (option == "--date" && i + 1 < argc) {
			i++;
			int year = 0;
			unsigned month = 0, of_month = 0;
			understood =
				std::sscanf(argv[i], "%d-%u-%u", &year, &month, &of_month) == 3;
			day = std::chrono::year{year} / std::chrono::month{month} /
				  std::chrono::day{of_month};
		} else if (option == "--do" && i + 1 < argc) {
			i++;
			const auto step = gestures::parse(argv[i]);
			understood = step.has_value();
			if (step) {
				steps.push_back(*step);
			}
		} else {
			understood = false;
		}
	}
	if (!understood) {
		(void)std::fprintf(
			stderr,
			"usage: %s display-library fixture bgrx-file [--startup] "
			"[--installing] [--date YYYY-MM-DD] [--frames bgr0-file] [--do "
			"gesture]...\n"
			"Draws what a display shows of a fixture into a raw BGRX file and "
			"prints what the display explains.\n"
			"  fixture    its name and the display settings, in one word "
			"list: \"busy tracks range=16\"\n"
			"  --startup  the screen before the first picture\n"
			"  --installing  the screen after the gestures, once the device "
			"is asked for its bootloader\n"
			"  --date     the day of the time the device says, 2026-01-15 "
			"without it\n"
			"  --frames   record gestures at 25 fps, advancing the fixture "
			"once per simulated second\n"
			"  --do       tap:X,Y  drag:X,Y,X,Y  hold:X,Y,X,Y  wait:MS  "
			"gnss:FIXTURE  device:MS  restart, one after the other.\n"
			"             gnss hands the device the GNSS data of that "
			"fixture\n"
			"             device lets the device run on that long, it stays "
			"at its scene otherwise\n"
			"             restart restarts the device\n",
			argv[0]);
		return 2;
	}
	std::string load_error;
	const airgrep_display_api* display =
		display_loader::load_api(argv[1], load_error);
	if (!display) {
		return fail(load_error.c_str());
	}
	display->load_zones(AIRGREP_TIME_ZONE_TABLE);

	struct ConnectionGuard {
		void operator()(airgrep_connection* c) const {
			airgrep_watch(c, 0);
			airgrep_disconnect(c);
		}
	};
	std::unique_ptr<airgrep_connection, ConnectionGuard> owned_connection(
		airgrep_connect_fixture(argv[2]));
	airgrep_connection* connection = nullptr;
	const auto talk_to = [&](airgrep_connection* device) {
		owned_connection.reset(device);
		connection = device;
		airgrep_set_day(connection, day.time_since_epoch().count());
		airgrep_watch(connection, startup ? 0 : 20);
	};
	talk_to(owned_connection.release());
	const auto pass = [&](uint32_t display_ms) {
		display->follow(connection, device::fixtures::kSerial);
		display->step(display_ms);
	};
	airgrep_status status;
	bool shown = false;
	// The conflict engine answers on a thread of its own. Waiting for it and
	// for the device takes no display time, so every run shows the same
	// moment.
	const auto rest = [&] {
		airgrep_status_of(connection, &status);
		const uint64_t pictures =
			std::max(kPicturesBeforeSettling,
					 status.pictures_read + kPicturesAfterChange);
		const auto deadline = std::chrono::steady_clock::now() + 5s;
		do {
			pass(0);
			std::this_thread::sleep_for(1ms);
			airgrep_status_of(connection, &status);
			shown = startup ? status.phase == AIRGREP_CONNECTED
							: status.pictures_read >= pictures;
		} while (!shown && status.phase != AIRGREP_ENDED &&
				 std::chrono::steady_clock::now() < deadline);
		if (shown && !startup) {
			shown = display->wait_for_conflicts(kConflictsWithinMs);
			pass(0);
		}
	};
	rest();
	for (uint32_t at = 0; shown && at < kSettleMs; at += kStepMs) {
		pass(kStepMs);
	}
	std::ofstream frames;
	if (frames_path) {
		frames.open(frames_path, std::ios::binary);
		if (!frames) {
			return fail("Cannot open the raw video file");
		}
	}
	uint32_t recorded_ms = 0;
	// Display time that is recorded: a touch moves in it, or nothing does.
	const auto show = [&](uint32_t lasts, const gestures::Touch* touch) {
		for (uint32_t at = 0; shown && at < lasts; at += kStepMs) {
			// Sample before publishing inputs at the same timestamp.
			if (frames_path && recorded_ms % 40 == 0) {
				frames.write(
					reinterpret_cast<const char*>(display->pixels()),
					std::streamsize{display->width} * display->height * 4);
			}
			if (frames_path && recorded_ms && recorded_ms % 1000 == 0) {
				airgrep_fixture_pass(connection, 1000);
				rest();
			}
			if (touch) {
				gestures::touch(*display, *touch, at);
			}
			pass(kStepMs);
			recorded_ms += kStepMs;
		}
	};
	for (const gestures::Step& step : steps) {
		if (const auto* report = std::get_if<gestures::GnssReport>(&step);
			shown && report) {
			connection->connection.update_gnss(report->gnss);
			rest();
			continue;
		}
		if (const auto* time = std::get_if<gestures::DeviceTime>(&step);
			shown && time) {
			airgrep_fixture_pass(connection, time->elapsed_ms);
			rest();
			continue;
		}
		if (std::holds_alternative<gestures::Restart>(step)) {
			if (!shown) {
				continue;
			}
			airgrep_reboot(connection);
			const auto reaches = [&](int phase) {
				const auto deadline = std::chrono::steady_clock::now() + 5s;
				do {
					pass(0);
					std::this_thread::sleep_for(1ms);
					airgrep_status_of(connection, &status);
				} while (status.phase != phase &&
						 std::chrono::steady_clock::now() < deadline);
			};
			reaches(AIRGREP_ENDED);
			// A recording shows the Startup screen, which is that of a device
			// before its first picture.
			const bool asked_for_startup = std::exchange(startup, true);
			talk_to(airgrep_reconnect_fixture(connection));
			reaches(AIRGREP_CONNECTED);
			show(frames_path ? kStartupMs : 0, nullptr);
			startup = asked_for_startup;
			airgrep_watch(connection, startup ? 0 : 20);
			rest();
			continue;
		}
		const auto* touch = std::get_if<gestures::Touch>(&step);
		const auto* wait = std::get_if<gestures::Wait>(&step);
		show(wait ? wait->display_ms : kGestureMs, touch);
		// A touch can ask the device for a change, such as a mute. The next
		// gesture comes after its answer, as a hand is slower than the device.
		if (touch) {
			rest();
		}
	}
	if (frames_path) {
		frames.close();
		if (!frames) {
			return fail("Cannot write the raw video file");
		}
	}
	if (shown && !steps.empty()) {
		rest();
		for (uint32_t at = 0; shown && at < kSettleAfterGesturesMs;
			 at += kStepMs) {
			pass(kStepMs);
		}
	}
	if (shown && installing) {
		airgrep_enter_bootloader(connection);
		for (uint32_t at = 0; at < kSettleMs; at += kStepMs) {
			pass(kStepMs);
		}
	}
	const bool written = shown && write(argv[3], *display);
	(void)std::fputs(display->explained(), stdout);
	if (!shown) {
		return fail(status.error[0] ? status.error : "The device sent nothing");
	}
	return written ? 0 : fail("Cannot write the BGRX file");
}
