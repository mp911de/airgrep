#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <future>
#include <memory>
#include <stdexcept>
#include <vector>

#include "check.hpp"
#include "device/emulator.hpp"
#include "device/inspect.hpp"
#include "device/maneuvers.hpp"
#include "remote/conflicts.hpp"
#include "remote/conversation.hpp"

namespace {
using namespace std::chrono_literals;

constexpr double kEncounterStartS =
	device::maneuvers::kMeetingFromLegStartS - 30;

struct Flight {
	device::EmulatedDevice device = device::make_booted_service_device();
	double seconds = kEncounterStartS;

	device::DeviceState next_picture() {
		device::fly(device, seconds++);
		device::Emulator emulator(device);
		remote::Conversation conversation(emulator);
		remote::Conversation::Step step =
			conversation.step({}, {.picture_interval = 1ms});
		if (!step.picture) {
			throw std::runtime_error("The device gave no picture");
		}
		return std::move(*step.picture);
	}
};

// The ConflictInput borrows the picture.
conflicts::ConflictInput conflict_input(const device::DeviceState& picture) {
	return {picture.states.adsbee, picture.traffic_listing.nearest_targets,
			picture.states.barometer,
			device::end_of_uptime_second_us(picture.hello)};
}

void await_update(remote::Conflicts& engine, conflicts::StateData& state,
				  unsigned expected_updates, bool expect_bands) {
	if (!engine.loop().wait_idle(2s) || !engine.take_latest(state)) {
		throw std::runtime_error(
			"Conflict update did not publish before the deadline");
	}
	CHECK_EQUAL(expected_updates, state.update_count);
	for (const auto& guide : state.bands) {
		CHECK((!guide.intervals().empty()) == expect_bands);
	}
}

struct Direct {
	conflicts::Monitor rounds;
	conflicts::StateData state;

	bool alert(const device::DeviceState& picture, bool indicator) {
		return rounds.alert(conflict_input(picture), indicator, state) ==
			   conflicts::BandSchedule::schedule;
	}
	void bands() {
		for (size_t guide = 0; guide < conflicts::kGuided; guide++) {
			rounds.calculate_bands(guide, state);
		}
	}
};

bool same(const conflicts::Band& a, const conflicts::Band& b) {
	return a.from == b.from && a.to == b.to && a.region == b.region;
}

size_t band_count(const conflicts::StateData& state) {
	size_t count = 0;
	for (const conflicts::Bands& bands : state.bands) {
		count += bands.intervals().size();
	}
	return count;
}

void check_same(const conflicts::StateData& expected,
				const conflicts::StateData& actual) {
	CHECK_EQUAL(expected.update_count, actual.update_count);
	CHECK_EQUAL(expected.band_updates_skipped, actual.band_updates_skipped);
	CHECK_EQUAL(expected.indicator, actual.indicator);
	CHECK_EQUAL(expected.result_count, actual.result_count);
	for (size_t i = 0; i < expected.result_count && i < actual.result_count;
		 i++) {
		const conflicts::AlertingResult &a = expected.results[i],
										&b = actual.results[i];
		CHECK(a.target.address == b.target.address &&
			  a.target.source == b.target.source &&
			  a.conflict.level == b.conflict.level &&
			  a.conflict.within_s == b.conflict.within_s);
	}
	for (size_t guide = 0; guide < conflicts::kGuided; guide++) {
		const conflicts::Bands &a = expected.bands[guide],
							   &b = actual.bands[guide];
		CHECK_EQUAL(a.intervals().size(), b.intervals().size());
		for (size_t i = 0; i < a.intervals().size() && i < b.intervals().size();
			 i++) {
			CHECK(same(a.intervals()[i], b.intervals()[i]));
		}
	}
}

void same_conflicts_does_not_compare_the_time_to_a_conflict() {
	Flight flight;
	const auto before = flight.next_picture();
	Direct engine;
	engine.alert(before, true);
	const auto threats = engine.state;
	engine.bands();
	CHECK(remote::same_conflicts(threats, engine.state, false));
	CHECK(!remote::same_conflicts(threats, engine.state, true));
	CHECK(threats.result_count != 0);
	auto clock_only = threats;
	++clock_only.update_count;
	clock_only.results[0].conflict.within_s = static_cast<uint16_t>(
		threats.results[0].conflict.within_s.value_or(0) + 1);
	CHECK(remote::same_conflicts(threats, clock_only, true));
	clock_only.results[0].conflict.enters_corrective_volume =
		!threats.results[0].conflict.enters_corrective_volume;
	CHECK(!remote::same_conflicts(threats, clock_only, false));
}

void a_loop_that_ends_runs_no_task_that_waits() {
	std::atomic<int> ran = 0;
	std::promise<void> running, open;
	{
		remote::Loop loop;
		loop.submit([&] {
			running.set_value();
			open.get_future().wait();
			ran++;
		});
		loop.submit([&] { ran++; });
		running.get_future().wait();
		loop.request_stop();
		open.set_value();
		CHECK(loop.wait_idle(2s));
	}
	CHECK_EQUAL(1, ran.load());
}

void duplicate_polls_do_not_advance_conflict_rounds() {
	Flight flight;
	remote::Conflicts engine;
	auto picture = flight.next_picture();
	const auto sample = conflict_input(picture);
	for (int i = 0; i < 5; ++i) {
		engine.alert(sample, true);
	}
	conflicts::StateData found;
	await_update(engine, found, 1, true);
	picture = flight.next_picture();
	engine.alert(conflict_input(picture), true);
	await_update(engine, found, 2, true);
	CHECK_EQUAL(0u, found.band_updates_skipped);
}

void a_continuing_encounter_keeps_its_completed_guidance() {
	Flight flight;
	flight.seconds = 66;
	remote::Conflicts engine;
	conflicts::StateData found;
	auto picture = flight.next_picture();
	engine.alert(conflict_input(picture), true);
	await_update(engine, found, 1, true);

	// Read exactly after alerting has cleared its working bands and before
	// recalculation.
	std::promise<void> start, paused, resume;
	engine.loop().submit([&] { start.get_future().wait(); });
	picture = flight.next_picture();
	std::ranges::reverse(picture.traffic_listing.nearest_targets);
	engine.alert(conflict_input(picture), true);
	engine.loop().submit([&] {
		paused.set_value();
		resume.get_future().wait();
	});
	start.set_value();
	paused.get_future().wait();
	CHECK(!engine.take_latest(found));
	CHECK(!found.bands[1].intervals().empty());
	resume.set_value();
	await_update(engine, found, 2, true);

	picture = flight.next_picture();
	picture.states.adsbee.last_gnss_report.position.fix = adsbee::Fix::none;
	engine.alert(conflict_input(picture), true);
	await_update(engine, found, 3, false);
}

void invalid_inputs_clear_guidance_before_queued_work_can_publish() {
	enum class Loss {
		fix,
		indicator,
		ownship,
		traffic,
		position,
		altitude,
		motion
	};
	for (const auto loss :
		 {Loss::fix, Loss::indicator, Loss::ownship, Loss::traffic,
		  Loss::position, Loss::altitude, Loss::motion}) {
		Flight flight;
		flight.seconds = 66;
		remote::Conflicts engine;
		Direct direct;
		conflicts::StateData found;
		auto picture = flight.next_picture();
		CHECK(direct.alert(picture, true));
		direct.bands();
		engine.alert(conflict_input(picture), true);
		await_update(engine, found, 1, true);

		std::promise<void> resume;
		engine.loop().submit([&] { resume.get_future().wait(); });
		picture = flight.next_picture();
		CHECK(direct.alert(picture, true));
		engine.alert(conflict_input(picture), true);
		auto& targets = picture.traffic_listing.nearest_targets;
		if (loss == Loss::fix) {
			picture.states.adsbee.last_gnss_report.position.fix =
				adsbee::Fix::none;
		} else if (loss == Loss::traffic) {
			targets.clear();
		}
		for (auto& t : targets) {
			if (loss == Loss::position) {
				t.target.position_valid = false;
			} else if (loss == Loss::altitude) {
				t.target.gnss_alt_valid = t.target.baro_alt_valid = false;
			} else if (loss == Loss::motion) {
				t.target.speed_valid = t.target.direction_valid = false;
				std::ranges::fill(t.past, traffic::Position{});
			}
		}
		auto invalid = conflict_input(picture);
		if (loss == Loss::ownship) {
			invalid.own_address = targets.front().target.address;
		}
		engine.alert(invalid, loss != Loss::indicator);
		direct.rounds.alert(invalid, loss != Loss::indicator, direct.state);
		direct.bands();
		CHECK(engine.take_latest(found));
		CHECK_EQUAL(0u, band_count(found));
		resume.set_value();
		CHECK(engine.loop().wait_idle(2s));
		CHECK(engine.take_latest(found));
		check_same(direct.state, found);
	}
}

void disabling_indicator_clears_previous_round() {
	Flight flight;
	remote::Conflicts engine;
	conflicts::StateData found;
	device::DeviceState picture = flight.next_picture();
	engine.alert(conflict_input(picture), true);
	await_update(engine, found, 1, true);
	CHECK(band_count(found) > 0);
	picture = flight.next_picture();
	engine.alert(conflict_input(picture), false);
	await_update(engine, found, 2, false);
	CHECK_EQUAL(0u, band_count(found));
}

void a_round_that_still_runs_skips_the_next() {
	Flight flight;
	remote::Conflicts engine;
	Direct direct;
	const device::DeviceState first = flight.next_picture();
	const device::DeviceState second = flight.next_picture();
	const device::DeviceState third = flight.next_picture();
	std::promise<void> open;
	engine.loop().submit([&] { open.get_future().wait(); });
	engine.alert(conflict_input(first), true);
	engine.alert(conflict_input(second), true);
	open.set_value();
	CHECK(direct.alert(first, true));
	CHECK(!direct.alert(second, true));
	direct.bands();
	conflicts::StateData found;
	await_update(engine, found, 2, true);
	CHECK(!remote::same_conflicts({}, found, true));
	CHECK_EQUAL(2u, found.update_count);
	CHECK_EQUAL(1u, found.band_updates_skipped);
	CHECK(band_count(found) > 0);
	check_same(direct.state, found);
	engine.alert(conflict_input(third), true);
	CHECK(direct.alert(third, true));
	direct.bands();
	await_update(engine, found, 3, true);
	CHECK_EQUAL(1u, found.band_updates_skipped);
	check_same(direct.state, found);
}

void shutdown_discards_pending_conflict_tasks() {
	Flight flight;
	const device::DeviceState picture = flight.next_picture();
	for (const bool alert_published : {false, true}) {
		std::promise<void> start, blocked, release;
		bool sentinel_ran = false;
		{
			remote::Conflicts engine;
			engine.loop().submit([&] { start.get_future().wait(); });
			if (alert_published) {
				engine.alert(conflict_input(picture), true);
			}
			engine.loop().submit([&] {
				blocked.set_value();
				release.get_future().wait();
			});
			if (!alert_published) {
				engine.alert(conflict_input(picture), true);
			}
			engine.loop().submit([&] { sentinel_ran = true; });
			start.set_value();
			blocked.get_future().wait();

			conflicts::StateData state;
			CHECK(engine.take_latest(state) == alert_published);
			if (alert_published) {
				CHECK(state.result_count > 0);
				CHECK_EQUAL(0u, band_count(state));
			}
			engine.loop().request_stop();
			release.set_value();
		}
		CHECK(!sentinel_ran);
	}
}
}

int main() {
	return check::run(
		{TEST(same_conflicts_does_not_compare_the_time_to_a_conflict),
		 TEST(a_loop_that_ends_runs_no_task_that_waits),
		 TEST(duplicate_polls_do_not_advance_conflict_rounds),
		 TEST(a_continuing_encounter_keeps_its_completed_guidance),
		 TEST(invalid_inputs_clear_guidance_before_queued_work_can_publish),
		 TEST(disabling_indicator_clears_previous_round),
		 TEST(a_round_that_still_runs_skips_the_next),
		 TEST(shutdown_discards_pending_conflict_tasks)});
}
