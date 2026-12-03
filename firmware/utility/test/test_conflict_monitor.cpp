#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <vector>

#include "benchmark.hpp"
#include "check.hpp"
#include "daidalus/monitor.hpp"
#include "display/display_model.hpp"
#include "earth/units.hpp"
#include "scenario.hpp"

namespace {
constexpr size_t kAircraft = 200;
constexpr int64_t kStart = 100'000'000;

struct Device {
	scenario::Traffic sky{kAircraft, benchmark::kSeed, benchmark::kLatitude,
						  benchmark::kLongitude, conflicts::kMaxBandTargets};
	std::vector<traffic::Target> slots =
		std::vector<traffic::Target>(traffic::kMaxTargets);
	std::vector<traffic::Position> history = std::vector<traffic::Position>(
		traffic::kMaxTargets * traffic::kHistorySeconds);
	traffic::Table table{slots.data(), slots.size(), history.data()};
	std::vector<traffic::Tracked> listed =
		std::vector<traffic::Tracked>(traffic::kListed);
	adsbee::StateData adsbee;
	barometer::StateData barometer;
	conflicts::Monitor monitor;
	conflicts::StateData state;
	int64_t now_us = kStart;
	bool fix = true;

	bool bands_due_after_next_second(bool indicator) {
		sky.step(1);
		now_us += 1'000'000;
		const scenario::Aircraft& own = sky.own();
		adsbee.last_gnss_report.position.fix =
			fix ? adsbee::Fix::fix_3d : adsbee::Fix::none;
		adsbee.last_gnss_report.position.latitude =
			static_cast<float>(own.latitude_deg);
		adsbee.last_gnss_report.position.longitude =
			static_cast<float>(own.longitude_deg);
		adsbee.last_gnss_report.position.altitude_ft =
			static_cast<int32_t>(std::lround(own.altitude_ft));
		adsbee.last_gnss_report.position.speed_kt = own.groundspeed_kt;
		adsbee.last_gnss_report.position.track_deg = own.true_track_deg;
		adsbee.last_gnss_report_us = now_us;
		barometer.status = Status::ok;
		barometer.altitude_m = own.altitude_ft / earth::feet_per_metre;
		barometer.updated_us = now_us;
		for (size_t i = 0; i < sky.traffic().size(); i++) {
			const scenario::Aircraft& aircraft = sky.traffic()[i];
			traffic::Target target;
			target.address = static_cast<uint32_t>(i + 1);
			target.position_valid = target.baro_alt_valid = true;
			target.direction_valid = target.speed_valid = true;
			target.baro_rate_valid = true;
			target.latitude = static_cast<float>(aircraft.latitude_deg);
			target.longitude = static_cast<float>(aircraft.longitude_deg);
			target.baro_alt_ft =
				static_cast<int32_t>(std::lround(aircraft.altitude_ft));
			target.track_deg = aircraft.true_track_deg;
			target.speed_kt =
				static_cast<int16_t>(std::lround(aircraft.groundspeed_kt));
			target.baro_rate_fpm =
				static_cast<int16_t>(std::lround(aircraft.vertical_fpm));
			table.upsert(target, now_us);
		}
		table.sample(now_us);
		traffic::Reference reference{
			adsbee.last_gnss_report.position.latitude,
			adsbee.last_gnss_report.position.longitude};
		const size_t count = table.nearest(fix ? &reference : nullptr,
										   listed.data(), listed.size());
		const conflicts::ConflictInput sources{
			.adsbee = adsbee,
			.traffic = std::span(listed).first(count),
			.barometer = barometer,

			.now_us = now_us};
		return monitor.alert(sources, indicator, state) ==
			   conflicts::BandSchedule::schedule;
	}

	void bands() {
		for (size_t guide = 0; guide < conflicts::kGuided; guide++) {
			monitor.calculate_bands(guide, state);
		}
	}

	display::ViewState model(bool indicator) const {
		display::UiSettings settings;
		settings.conflict_indicator = indicator;
		display::ConflictResults results;
		conflicts::show(state, results);
		display::Model updated({});
		updated.update(adsbee.gnss_at(now_us).position);
		updated.update(display::usable_reading(barometer, now_us));
		updated.update(settings);
		updated.update(results);
		return updated.view_state();
	}

	uint32_t alerting() const {
		return static_cast<uint32_t>(std::count_if(
			state.results.begin(), state.results.begin() + state.result_count,
			[](const conflicts::AlertingResult& result) {
				return result.conflict.level != conflicts::Level::other;
			}));
	}

	size_t band_count() const {
		size_t count = 0;
		for (const conflicts::Bands& bands : state.bands) {
			count += bands.intervals().size();
		}
		return count;
	}
};

void alerts_without_the_switch() {
	Device device;
	for (int second = 0; second < 3; second++) {
		CHECK(!device.bands_due_after_next_second(false));
	}
	CHECK_EQUAL(3u, device.state.update_count);
	CHECK(!device.state.indicator);
	CHECK(device.state.result_count > 0);
	CHECK(device.alerting() >= conflicts::kMaxBandTargets);
	CHECK_EQUAL(0u, device.band_count());
	CHECK_EQUAL(0u, device.state.band_updates_skipped);
}

void bands_follow_with_the_switch() {
	Device device;
	for (int second = 0; second < 3; second++) {
		CHECK(device.bands_due_after_next_second(true));
		device.bands();
		for (const conflicts::Bands& bands : device.state.bands) {
			CHECK(!bands.intervals().empty());
		}
	}
	CHECK(device.state.indicator);
	CHECK_EQUAL(0u, device.state.band_updates_skipped);
}

void a_round_that_still_runs_skips_the_next() {
	Device device;
	CHECK(device.bands_due_after_next_second(true));
	device.monitor.calculate_bands(0, device.state);
	CHECK(!device.bands_due_after_next_second(true));
	CHECK_EQUAL(1u, device.state.band_updates_skipped);
	device.monitor.calculate_bands(1, device.state);
	CHECK(!device.bands_due_after_next_second(true));
	CHECK_EQUAL(2u, device.state.band_updates_skipped);
	device.monitor.calculate_bands(2, device.state);
	CHECK(device.bands_due_after_next_second(true));
	CHECK_EQUAL(2u, device.state.band_updates_skipped);
	CHECK_EQUAL(4u, device.state.update_count);
}

void band_results_belong_to_their_round() {
	Device device;
	CHECK(device.bands_due_after_next_second(true));
	device.bands();
	for (const auto& bands : device.state.bands) {
		CHECK(!bands.intervals().empty());
	}
	CHECK(device.bands_due_after_next_second(true));
	device.monitor.calculate_bands(0, device.state);
	CHECK(!device.state.bands[0].intervals().empty());
	CHECK_EQUAL(0u, device.state.bands[1].intervals().size());
	CHECK_EQUAL(0u, device.state.bands[2].intervals().size());
	const auto shown = device.model(true);
	CHECK(shown.traffic.track_bands.empty());
	CHECK(shown.traffic.speed_bands.empty());
}

void a_band_that_never_runs_holds_nothing_up() {
	Device device;
	CHECK(device.bands_due_after_next_second(true));
	device.monitor.calculate_bands(0, device.state);
	device.monitor.release_pending_band_task();
	device.monitor.release_pending_band_task();
	CHECK(device.bands_due_after_next_second(true));
	CHECK_EQUAL(0u, device.state.band_updates_skipped);
}

void the_switch_goes_off_within_a_round() {
	Device device;
	CHECK(device.bands_due_after_next_second(true));
	device.bands();
	CHECK(device.band_count() > 0);
	CHECK(device.bands_due_after_next_second(true));
	device.monitor.calculate_bands(0, device.state);
	CHECK(!device.bands_due_after_next_second(false));
	CHECK_EQUAL(0u, device.band_count());
	device.monitor.calculate_bands(1, device.state);
	device.monitor.calculate_bands(2, device.state);
	CHECK_EQUAL(0u, device.band_count());
	CHECK_EQUAL(0u, device.state.band_updates_skipped);
	CHECK(device.bands_due_after_next_second(true));
}

void no_bands_without_a_fix() {
	Device device;
	CHECK(device.bands_due_after_next_second(true));
	device.bands();
	device.fix = false;
	CHECK(!device.bands_due_after_next_second(true));
	CHECK_EQUAL(0u, device.state.result_count);
	CHECK_EQUAL(0u, device.band_count());
	CHECK_EQUAL(0u, device.state.band_updates_skipped);
	device.fix = true;
	CHECK(device.bands_due_after_next_second(true));
}

}

int main() {
	return check::run({TEST(alerts_without_the_switch),
					   TEST(bands_follow_with_the_switch),
					   TEST(a_round_that_still_runs_skips_the_next),
					   TEST(band_results_belong_to_their_round),
					   TEST(a_band_that_never_runs_holds_nothing_up),
					   TEST(the_switch_goes_off_within_a_round),
					   TEST(no_bands_without_a_fix)});
}
