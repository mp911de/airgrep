#include <array>
#include <cmath>
#include <cstring>
#include <string_view>
#include <utility>
#include <vector>

#include "check.hpp"
#include "display/display_model.hpp"
#include "earth/great_circle.hpp"
#include "earth/units.hpp"
#include "system/health.hpp"

namespace {
using charger::BatteryStatus;
using conflicts::Level;

constexpr int64_t kNow = 100'000'000;

earth::LatitudeLongitude from_own_ship(float distance_nm, float bearing_deg) {
	return earth::destination(50, 8, {distance_nm, bearing_deg});
}

struct Device {
	adsbee::StateData adsbee;
	std::vector<traffic::Tracked> traffic;
	barometer::StateData barometer;
	battery::StateData battery;
	charger::StateData charger;
	expander::StateData expander;
	wifi::StateData wifi;
	struct Inputs : display::ViewInputs {
		explicit Inputs(const display::ViewInputs& inputs)
			: display::ViewInputs(inputs) {}
		int64_t monotonic_now_us = 0;
		display::UiSettings settings;
		settings::Settings device_settings = settings::defaults();
		display::Clock clock;
		std::span<const conflicts::AlertingResult> conflicts;
		std::span<const conflicts::Band> track_bands, altitude_bands,
			speed_bands;
	};
	Inputs inputs{display::ViewInputs{.battery = battery,
									  .charger = charger,
									  .expander = expander,
									  .wifi = wifi}};
	std::array<display::Target, 4> targets;
	display::Model model{targets};

	Device() {
		adsbee.last_gnss_report.position.fix = adsbee::Fix::fix_3d;
		adsbee.last_gnss_report.position.latitude = 50;
		adsbee.last_gnss_report.position.longitude = 8;
		adsbee.last_gnss_report.position.track_deg = 90;
		adsbee.last_gnss_report.position.altitude_ft = 3000;
		adsbee.last_gnss_report_us = kNow;
		barometer.status = Status::ok;
		barometer.updated_us = kNow;
		barometer.altitude_m = 3000 / earth::feet_per_metre;
		inputs.monotonic_now_us = kNow;
		inputs.settings.radar_range_nm = 32;
	}

	traffic::Target& add(const char* callsign, uint32_t address, float north_nm,
						 int32_t altitude_ft) {
		traffic::Target target;
		std::strncpy(target.callsign, callsign, sizeof target.callsign - 1);
		target.address = address;
		target.last_seen_us = kNow;
		target.position_valid = target.baro_alt_valid = true;
		target.latitude = from_own_ship(north_nm, 0).latitude;
		target.longitude = 8;
		target.baro_alt_ft = altitude_ft;
		traffic.push_back({target, {}});
		return traffic.back().target;
	}

	conflicts::ConflictInput conflict_input() const {
		return {adsbee, traffic, barometer, inputs.monotonic_now_us,
				inputs.device_settings.own_address};
	}

	void update(display::Model& updated) const {
		updated.update(std::span<const traffic::Tracked>(traffic));
		updated.update(adsbee.gnss_at(inputs.monotonic_now_us).position);
		updated.update(adsbee, inputs.monotonic_now_us);
		updated.update(
			display::usable_reading(barometer, inputs.monotonic_now_us));
		updated.update(inputs.settings);
		updated.update(display::ConflictResults{
			inputs.conflicts, inputs.track_bands, inputs.altitude_bands,
			inputs.speed_bands});
		updated.update(inputs.clock);
		updated.update(display::TimeZones{});
		updated.update(static_cast<const display::ViewInputs&>(inputs));
		updated.update(inputs.device_settings);
	}

	display::ViewState map(display::Model& updated) const {
		update(updated);
		return updated.view_state();
	}

	display::ViewState map() { return map(model); }

	display::RelativeTarget relate(size_t report) {
		update(model);
		return model.relate_to_own_ship(report);
	}
};

void battery_states() {
	Device device;
	device.battery.soc = 77.6f;
	device.battery.rate = -10;
	device.battery.charge_duration_hours = {.value = 4.5f, .valid = 1};
	display::ViewState shown = device.map();
	CHECK(shown.battery.status == BatteryStatus::discharging);
	CHECK_EQUAL(78, shown.battery.percent);
	CHECK(shown.battery.remaining_min == 270);
	CHECK(!shown.battery.to_full_min);

	device.charger.readings.status1.charge = 3;
	device.battery.rate = 20;
	device.battery.charge_duration_hours = {.value = 1.25f, .valid = 1};
	shown = device.map();
	CHECK(shown.battery.status == BatteryStatus::charging);
	CHECK(shown.battery.to_full_min == 75);
	CHECK(!shown.battery.remaining_min);

	device.battery.charge_duration_hours = {};
	CHECK(!device.map().battery.to_full_min);

	device.charger.readings.status1.charge = charger::kChargeDone;
	CHECK(device.map().battery.status == BatteryStatus::full);

	device.charger.battery_detected = BatteryDetected::absent;
	CHECK(device.map().battery.status == BatteryStatus::absent);
	device.charger.battery_detected = BatteryDetected::unknown;
	device.battery.status = Status::off;
	CHECK(device.map().battery.status == BatteryStatus::absent);

	device.battery.soc = 104;
	CHECK_EQUAL(100, device.map().battery.percent);
	device.battery.soc = -3;
	CHECK_EQUAL(0, device.map().battery.percent);
}

void gnss() {
	using adsbee::GnssAntenna;
	Device device;
	adsbee::Gnss& gnss = device.adsbee.last_gnss_report;
	gnss.satellites_used = 11;
	const display::ViewState shown = device.map();
	CHECK(shown.gnss.fix == adsbee::Fix::fix_3d);
	CHECK_EQUAL(11, shown.gnss.satellites);
	CHECK(shown.gnss.antenna == GnssAntenna::unknown);

	const struct {
		int8_t antenna, power;
		GnssAntenna expected;
	} antennas[] = {
		{-1, -1, GnssAntenna::unknown}, {0, 1, GnssAntenna::unknown},
		{1, 1, GnssAntenna::unknown},   {2, 1, GnssAntenna::active},
		{2, 2, GnssAntenna::active},    {2, 0, GnssAntenna::passive},
		{3, 1, GnssAntenna::shorted},   {4, 1, GnssAntenna::disconnected}};
	for (const auto& [antenna, power, expected] : antennas) {
		gnss.antenna = static_cast<adsbee::AntennaStatus>(antenna);
		gnss.antenna_power = static_cast<adsbee::AntennaPower>(power);
		CHECK(device.map().gnss.antenna == expected);
	}

	using enum adsbee::GnssSignalQuality;
	const struct {
		int16_t cno;
		adsbee::GnssSignalQuality quality;
	} signals[] = {{-1, none}, {0, none},  {12, weak}, {29, weak},
				   {30, fair}, {39, fair}, {40, good}};
	for (const auto& [cno, quality] : signals) {
		gnss.max_cno_dbhz = cno;
		CHECK(device.map().gnss.signal_quality == quality);
	}

	gnss.satellites_used = -1;
	CHECK_EQUAL(0, device.map().gnss.satellites);
	device.adsbee.last_gnss_report_us = kNow - kStateMaxAgeUs - 1;
	gnss.satellites_used = 11;
	CHECK(device.map().gnss.fix == adsbee::Fix::none);
	CHECK_EQUAL(0, device.map().gnss.satellites);
	CHECK(device.map().gnss.signal_quality == none);
	CHECK(device.map().gnss.antenna == GnssAntenna::unknown);
	device.adsbee.last_gnss_report_us = 0;
	CHECK(device.map().gnss.fix == adsbee::Fix::none);
	device.adsbee.last_gnss_report_us = kNow;
	gnss.position.fix = adsbee::Fix::fix_2d;
	CHECK(device.map().gnss.fix == adsbee::Fix::fix_2d);
	gnss.position.fix = adsbee::Fix::none;
	CHECK(device.map().gnss.fix == adsbee::Fix::none);
}

void health_levels() {
	using health::Severity;
	using health::severity;
	CHECK(severity(0) == Severity::ok);
	CHECK(severity(health::kRequiredI2cDeviceMissing) == Severity::failure);
	CHECK(severity(health::kBatteryOverheated) == Severity::failure);
	CHECK(severity(health::kGnssAntennaOpen) == Severity::caution);
	CHECK(severity(health::kCpu) == Severity::caution);
	CHECK(severity(health::kCpu | health::kAdsbee) == Severity::caution);
	CHECK(severity(health::kAdsbee | health::kAdsbeeTimeout) ==
		  Severity::failure);
	CHECK(severity(health::kCpu | health::kMemory) == Severity::caution);
}

void device_facts() {
	Device device;
	device.inputs.device_id = "airgrep-0123456789ab";
	device.inputs.version = "0.1.0";
	device.expander.input.mute = true;
	display::ViewState shown = device.map();
	CHECK(shown.mode == display::Mode::on);
	CHECK(shown.muted);
	CHECK(!shown.wifi.on);
	CHECK_EQUAL(std::string_view("airgrep-0123456789ab"), shown.wifi.network);
	CHECK_EQUAL(std::string_view(""), shown.wifi.password);

	device.wifi.slider_enabled = device.wifi.reported_known = true;
	std::strcpy(device.wifi.last_reported_config.ssid, "airgrep-net");
	std::strcpy(device.wifi.last_reported_config.password, "secret");
	shown = device.map();
	CHECK(shown.wifi.on);
	CHECK_EQUAL(std::string_view("airgrep-net"), shown.wifi.network);
	CHECK_EQUAL(std::string_view("secret"), shown.wifi.password);

	device.inputs.starting = true;
	CHECK(device.map().mode == display::Mode::starting);
	device.inputs.mode = POWER_MODE_UNKNOWN;
	CHECK(device.map().mode == display::Mode::starting);
	device.inputs.mode = POWER_MODE_OFF;
	CHECK(device.map().mode == display::Mode::off);
	device.inputs.mode = POWER_MODE_CHARGER;
	CHECK(device.map().mode == display::Mode::starting);
	device.inputs.installing = true;
	CHECK(device.map().mode == display::Mode::installing);
	device.inputs.starting = false;
	device.inputs.mode = POWER_MODE_OFF;
	CHECK(device.map().mode == display::Mode::installing);
	device.inputs.installing = false;
	device.inputs.mode = POWER_MODE_CHARGER;
	shown = device.map();
	CHECK(shown.mode == display::Mode::charger);
}

bool near(float expected, float actual) {
	return std::fabs(expected - actual) < 0.01f;
}

void placement() {
	Device device;
	traffic::Target& north = device.add("NORTH", 0x111111, 3, 3500);
	north.direction_valid = true;
	north.track_deg = 180;
	north.baro_rate_valid = true;
	north.baro_rate_fpm = -640;
	north.vertical_trend_samples = -3;
	const display::ViewState shown = device.map();
	CHECK_EQUAL(1u, shown.traffic.targets.size());
	const display::Target& target = shown.traffic.targets[0];
	CHECK_EQUAL(std::string_view("NORTH"), target.callsign);
	CHECK(target.distance_nm > 2.99f && target.distance_nm < 3.01f);
	CHECK_EQUAL(270, target.bearing_deg);
	CHECK(target.track_valid);
	CHECK_EQUAL(90, target.track_deg);
	CHECK(target.relative_altitude_hundreds_ft == 5);
	CHECK(target.vertical_trend == traffic::VerticalTrend::descending);
	CHECK(target.level == Level::other);
	CHECK(!target.own_ship_candidate);
}
void relative_altitude_compares_heights_above_the_ellipsoid() {
	Device device;
	auto& north = device.add("NORTH", 1, 3, 3500);
	device.barometer.altitude_m = 5500 / earth::feet_per_metre;
	north.baro_alt_valid = false;
	north.gnss_alt_valid = true;
	north.gnss_alt_ft = 2757;
	north.baro_rate_valid = false;
	CHECK(!device.map().traffic.targets[0].relative_altitude_hundreds_ft);
	device.adsbee.last_gnss_report.position.geoid_separation_ft = 157;
	CHECK(device.map().traffic.targets[0].relative_altitude_hundreds_ft == -4);
	CHECK(device.map().traffic.targets[0].vertical_trend ==
		  traffic::VerticalTrend::level);
}

void altimeter_inputs() {
	Device device;
	device.barometer.pressure_hpa = 932.3f;
	device.adsbee.last_gnss_report.position.altitude_ft = 2350;
	const display::ViewState shown = device.map();
	CHECK(shown.pressure_hpa == 932.3f);
	CHECK(shown.gnss.msl_ft == 2350);

	device.adsbee.last_gnss_report.position.fix = adsbee::Fix::fix_2d;
	CHECK(!device.map().gnss.msl_ft);
	device.barometer.pressure_hpa = 0;
	CHECK(!device.map().pressure_hpa);
	device.barometer.pressure_hpa = 932.3f;
	device.barometer.status = Status::off;
	CHECK(!device.map().pressure_hpa);
}

void altimeter_setting_survives_unit_change() {
	Device device;
	CHECK(device.map().altimeter == display::Altimeter{});

	const display::Altimeter entered{
		.mode = earth::AltimeterMode::qnh,
		.setting = earth::AltimeterSetting{display::PressureUnit::hpa, 1021}};
	device.model.update(entered);
	CHECK(device.map().altimeter == entered);

	device.inputs.settings.pressure_unit = display::PressureUnit::inhg;
	CHECK(device.map().altimeter == entered);
}

void altitude_filter() {
	Device device;
	device.add("ABOVE", 1, 1, 6000);
	device.add("BELOW", 2, 2, 0);
	device.add("EDGE", 3, 3, 6001);
	device.add("UNKNOWN", 4, 4, 0).baro_alt_valid = false;
	display::ViewState shown = device.map();
	CHECK_EQUAL(3000, shown.altitude_filter_ft);
	const char* within[] = {"ABOVE", "BELOW", "UNKNOWN"};
	CHECK_EQUAL(3u, shown.traffic.targets.size());
	for (size_t i = 0; i < shown.traffic.targets.size(); i++) {
		CHECK_EQUAL(std::string_view(within[i]),
					shown.traffic.targets[i].callsign);
	}

	device.inputs.device_settings.altitude_filter_ft = 1000;
	shown = device.map();
	CHECK_EQUAL(1u, shown.traffic.targets.size());
	CHECK_EQUAL(std::string_view("UNKNOWN"), shown.traffic.targets[0].callsign);

	device.inputs.device_settings.altitude_filter_ft = 0;
	CHECK_EQUAL(4u, device.map().traffic.targets.size());
}

void target_at_rest_beyond_ring_is_marked() {
	Device device;
	device.inputs.settings.radar_range_nm = 4;
	device.adsbee.last_gnss_report.position.speed_kt = 120;
	device.add("NEAR", 2, 4.1f, 3000);
	device.add("INSIDE", 3, 3.5f, 3000);
	device.add("FAR", 1, 9.9f, 3000);
	const display::ViewState shown = device.map();
	CHECK_EQUAL(3u, shown.traffic.targets.size());
	CHECK_EQUAL(1u, shown.traffic.inside);
	CHECK_EQUAL(std::string_view("INSIDE"), shown.traffic.targets[0].callsign);
	CHECK_EQUAL(std::string_view("NEAR"), shown.traffic.targets[1].callsign);
	CHECK(shown.traffic.targets[1].show_beyond_ring_marker);
	CHECK_EQUAL(std::string_view("FAR"), shown.traffic.targets[2].callsign);
	CHECK(!shown.traffic.targets[2].show_beyond_ring_marker);
}
void alerting_result_overrides_target_at_rest() {
	Device device;
	device.inputs.settings.radar_range_nm = 4;
	device.adsbee.last_gnss_report.position.speed_kt = 120;
	device.add("NEAR", 2, 4.1f, 3000);
	device.add("FAR", 1, 9.9f, 3000);
	const conflicts::AlertingResult results[] = {
		{{1, traffic::Source::adsb}, {.enters_corrective_volume = true}},
		{{2, traffic::Source::adsb}, {}}};
	device.inputs.conflicts = results;
	const auto shown = device.map();
	CHECK_EQUAL(2u, shown.traffic.targets.size());
	CHECK_EQUAL(2u, shown.traffic.targets[0].address);
	CHECK(!shown.traffic.targets[0].show_beyond_ring_marker);
	CHECK_EQUAL(1u, shown.traffic.targets[1].address);
	CHECK(shown.traffic.targets[1].show_beyond_ring_marker);
}

void conflict_bypasses_altitude_filter_and_sorts_first() {
	Device device;
	device.inputs.settings.radar_range_nm = 4;
	device.add("NEAR", 2, 4.1f, 3000);
	device.add("FAR", 1, 9.9f, 9000);
	CHECK_EQUAL(1u, device.map().traffic.targets.size());
	conflicts::AlertingResult advisory{{1, traffic::Source::adsb},
									   {.level = Level::advisory,
										.within_s = 40,
										.enters_corrective_volume = true}};
	device.inputs.conflicts = {&advisory, 1};
	const auto shown = device.map();
	CHECK_EQUAL(2u, shown.traffic.targets.size());
	CHECK_EQUAL(1u, shown.traffic.targets[0].address);
	CHECK(shown.traffic.targets[0].level == Level::advisory);
	CHECK(shown.traffic.targets[0].conflict_in_s == 40);
	CHECK(shown.traffic.targets[0].show_beyond_ring_marker);
}

void same_address_different_source() {
	Device device;
	device.add("ICAO", 1, 2, 7500).source = traffic::Source::adsb;
	device.add("NONICAO", 1, 2, 7500).source = traffic::Source::adsb_other;
	conflicts::AlertingResult results[] = {
		{{1, traffic::Source::adsb}, {.level = Level::alert}},
		{{1, traffic::Source::adsb_other}, {}}};
	device.inputs.conflicts = results;
	display::ViewState shown = device.map();
	CHECK_EQUAL(1u, shown.traffic.targets.size());
	CHECK(shown.traffic.alert);
	CHECK(!shown.traffic.targets.empty() &&
		  std::string_view(shown.traffic.targets.front().callsign) == "ICAO");
	CHECK(device.relate(1).exclusion_reason ==
		  display::ExclusionReason::altitude_filter);

	results[1].conflict.level = Level::advisory;
	shown = device.map();
	CHECK_EQUAL(2u, shown.traffic.targets.size());
	if (shown.traffic.targets.size() != 2) {
		return;
	}
	CHECK(shown.traffic.targets[0].source != shown.traffic.targets[1].source);
	CHECK(shown.traffic.targets[0].level == Level::alert);
	CHECK(shown.traffic.targets[1].level == Level::advisory);
	for (traffic::Tracked& tracked : device.traffic) {
		tracked.target.muted = true;
	}
	shown = device.map();
	CHECK(!shown.traffic.alert);
	CHECK(shown.traffic.targets.size() == 2 && shown.traffic.targets[0].muted &&
		  shown.traffic.targets[1].muted);
}

void bands() {
	using conflicts::Band;
	Device device;
	const Band track[] = {{-20, 20, conflicts::BandRegion::corrective},
						  {210, 270, conflicts::BandRegion::preventive}};
	const Band altitude[] = {{-200, 500, conflicts::BandRegion::preventive}};
	const Band speed[] = {{-10, 40, conflicts::BandRegion::warning},
						  {40, 50, conflicts::BandRegion::recovery}};
	device.inputs.track_bands = track;
	device.inputs.altitude_bands = altitude;
	device.inputs.speed_bands = speed;

	display::ViewState shown = device.map();
	CHECK_EQUAL(0u, shown.traffic.track_bands.size());
	CHECK_EQUAL(0u, shown.traffic.altitude_bands.size());
	CHECK_EQUAL(0u, shown.traffic.speed_bands.size());

	device.inputs.settings.conflict_indicator = true;
	shown = device.map();
	CHECK_EQUAL(2u, shown.traffic.track_bands.size());
	CHECK_EQUAL(-20, shown.traffic.track_bands[0].from);
	CHECK_EQUAL(20, shown.traffic.track_bands[0].to);
	CHECK(shown.traffic.track_bands[0].region ==
		  conflicts::BandRegion::corrective);
	CHECK_EQUAL(1u, shown.traffic.altitude_bands.size());
	CHECK_EQUAL(2u, shown.traffic.speed_bands.size());
	CHECK(shown.traffic.speed_bands[1].region ==
		  conflicts::BandRegion::recovery);

	device.adsbee.last_gnss_report.position.fix = adsbee::Fix::none;
	shown = device.map();
	CHECK_EQUAL(0u, shown.traffic.track_bands.size());
	CHECK_EQUAL(0u, shown.traffic.altitude_bands.size());
	CHECK_EQUAL(0u, shown.traffic.speed_bands.size());
}

struct HeadOnEncounter {
	static constexpr float speed_kt = 100;
	static constexpr float separation_nm = 2;
	Device device;
	conflicts::Detector conflicts;
	traffic::Target* target;
	std::array<conflicts::AlertingResult, 4> results;

	explicit HeadOnEncounter(int32_t altitude_ft)
		: target(&device.add("AHEAD", 1, 0, altitude_ft)) {
		device.adsbee.last_gnss_report.position.speed_kt = speed_kt;
		target->direction_valid = target->speed_valid = true;
		target->baro_rate_valid = true;
		target->track_deg = 270;
		target->speed_kt = speed_kt;
	}

	display::Target fly(int seconds, float own_baro_climb_fpm = 0) {
		size_t count = 0;
		for (int second = 0; second <= seconds; second++) {
			const float flown = speed_kt * static_cast<float>(second) / 3600;
			device.inputs.monotonic_now_us = kNow + second * 1000000LL;
			device.adsbee.last_gnss_report_us = device.barometer.updated_us =
				target->last_seen_us = device.inputs.monotonic_now_us;
			device.adsbee.last_gnss_report.position.longitude =
				from_own_ship(flown, 90).longitude;
			target->longitude =
				from_own_ship(separation_nm - flown, 90).longitude;
			device.barometer.altitude_m =
				(3000 + own_baro_climb_fpm * static_cast<float>(second) / 60) /
				earth::feet_per_metre;
			count =
				conflicts.detect(device.conflict_input(), results).value_or(0);
		}
		device.inputs.conflicts = std::span(results).first(count);
		return device.map().traffic.targets[0];
	}
};

void conflict() {
	HeadOnEncounter head_on(3000);
	display::Target shown = head_on.fly(5);
	CHECK(shown.level == Level::alert);
	CHECK(shown.conflict_in_s && *shown.conflict_in_s < 30);

	HeadOnEncounter above(4500);
	shown = above.fly(5);
	CHECK(shown.level == Level::other);
	CHECK(!shown.conflict_in_s);

	HeadOnEncounter hovering(3000);
	hovering.target->direction_valid = false;
	hovering.target->speed_kt = 0;
	hovering.fly(5);
	CHECK(hovering.results[0].conflict.enters_corrective_volume);

	HeadOnEncounter silent(3000);
	silent.target->baro_rate_valid = false;
	const display::Target no_rate = silent.fly(5);
	HeadOnEncounter level(3000);
	level.target->baro_rate_fpm = 0;
	const display::Target level_flight = level.fly(5);
	CHECK(level_flight.level == Level::alert);
	CHECK(no_rate.level == level_flight.level);
	CHECK(level_flight.conflict_in_s == no_rate.conflict_in_s);

	HeadOnEncounter unknown(3000);
	unknown.target->speed_valid = false;
	shown = unknown.fly(5);
	CHECK(shown.level == Level::other);
	CHECK(!shown.conflict_in_s);
}

void climbing_into_target() {
	HeadOnEncounter climbing(4500);
	CHECK(climbing.fly(8, 3000).level != Level::other);
}

void inside_ring_precedes_outside_alert() {
	Device device;
	device.inputs.settings.radar_range_nm = 4;
	device.add("ALERT", 1, 5, 3000);
	device.add("OTHER", 2, 3, 3000);
	device.add("ADVISORY", 3, 3.5f, 3000);
	const conflicts::AlertingResult results[] = {
		{{1, traffic::Source::adsb}, {.level = Level::alert}},
		{{3, traffic::Source::adsb}, {.level = Level::advisory}}};
	device.inputs.conflicts = results;
	const display::ViewState shown = device.map();
	CHECK_EQUAL(3u, shown.traffic.targets.size());
	CHECK_EQUAL(2u, shown.traffic.inside);
	CHECK(shown.traffic.targets[0].level == Level::advisory);
	CHECK(shown.traffic.targets[1].level == Level::other);
	CHECK(shown.traffic.targets[2].level == Level::alert);
}

void ring_hysteresis() {
	Device device;
	device.inputs.settings.radar_range_nm = 4;
	device.adsbee.last_gnss_report.position.speed_kt = 150;
	traffic::Target& target = device.add("HOVER", 1, 0, 3000);
	const struct {
		float north_nm;
		size_t expected_inside;
	} path[] = {{3.95f, 0}, {4.05f, 0}, {3.95f, 0}, {3.85f, 1}, {3.95f, 1},
				{4.05f, 1}, {3.95f, 1}, {4.15f, 0}, {4.05f, 0}, {3.95f, 0}};
	for (const auto& [north_nm, inside] : path) {
		target.latitude = from_own_ship(north_nm, 0).latitude;
		const display::ViewState shown = device.map();
		CHECK_EQUAL(1u, shown.traffic.targets.size());
		CHECK_EQUAL(inside, shown.traffic.inside);
		CHECK_EQUAL(inside == 1, (shown.traffic.targets[0].radar_position ==
								  display::RadarPosition::inside_ring));
	}

	target.latitude = from_own_ship(3.85f, 0).latitude;
	CHECK_EQUAL(1u, device.map().traffic.inside);
	device.inputs.settings.radar_range_nm = 2;
	CHECK_EQUAL(0u, device.map().traffic.inside);
}

display::Target colocated_unconfigured_target(uint16_t track_deg) {
	HeadOnEncounter own(3000);
	own.target->track_deg = track_deg;
	size_t count = 0;
	for (int second = 0; second <= 5; second++) {
		own.device.inputs.monotonic_now_us = kNow + second * 1000000LL;
		own.device.adsbee.last_gnss_report_us =
			own.device.barometer.updated_us = own.target->last_seen_us =
				own.device.inputs.monotonic_now_us;
		own.device.adsbee.last_gnss_report.position.longitude =
			own.target->longitude =
				from_own_ship(100.0f * static_cast<float>(second) / 3600, 90)
					.longitude;
		count = own.conflicts.detect(own.device.conflict_input(), own.results)
					.value_or(0);
	}
	own.device.inputs.conflicts = std::span(own.results).first(count);
	return own.device.map().traffic.targets[0];
}

void own_transponder() {
	const display::Target shown = colocated_unconfigured_target(90);
	CHECK(shown.own_ship_candidate);
	CHECK(shown.level == Level::other);
	CHECK(!shown.conflict_in_s);
	CHECK(colocated_unconfigured_target(0).level == Level::alert);
}

void unknown_altitude() {
	Device device;
	device.inputs.device_settings.altitude_filter_ft = 0;
	traffic::Target& near = device.add("NEAR", 0x111111, 0.05f, 9000);

	device.barometer.updated_us = kNow - kStateMaxAgeUs - 1;
	const auto relative_altitude = [&] {
		return device.relate(0).relative_altitude_ft;
	};
	CHECK(!relative_altitude());
	CHECK(!device.map().traffic.targets[0].relative_altitude_hundreds_ft);
	CHECK(!device.map().traffic.targets[0].own_ship_candidate);

	device.barometer.updated_us = kNow;
	device.barometer.status = Status::off;
	CHECK(!device.map().traffic.targets[0].own_ship_candidate);
	device.barometer.status = Status::ok;
	device.barometer.altitude_m = NAN;
	CHECK(!relative_altitude());
	CHECK(!device.map().traffic.targets[0].relative_altitude_hundreds_ft);

	device.barometer.altitude_m = 0;
	near.baro_alt_ft = 0;
	CHECK(relative_altitude() == 0);
	CHECK(device.map().traffic.targets[0].relative_altitude_hundreds_ft == 0);
	near.baro_alt_ft = -99;
	CHECK(device.map().traffic.targets[0].relative_altitude_hundreds_ft == 0);
	near.baro_alt_ft = 200;
	CHECK(device.map().traffic.targets[0].own_ship_candidate);
	near.baro_alt_ft = 201;
	CHECK(!device.map().traffic.targets[0].own_ship_candidate);
	near.baro_alt_ft = 37000;
	CHECK(relative_altitude() == 37000);
	CHECK(device.map().traffic.targets[0].relative_altitude_hundreds_ft == 370);
	near.baro_alt_ft = INT32_MAX;
	CHECK(device.map().traffic.targets[0].relative_altitude_hundreds_ft ==
		  INT16_MAX);
	near.baro_alt_valid = false;
	near.gnss_alt_valid = true;
	near.gnss_alt_ft = INT32_MIN;
	device.adsbee.last_gnss_report.position.altitude_ft = INT32_MAX;
	device.adsbee.last_gnss_report.position.geoid_separation_ft = 157;
	CHECK(device.map().traffic.targets[0].relative_altitude_hundreds_ft ==
		  INT16_MIN);

	near.latitude = NAN;
	CHECK_EQUAL(0u, device.map().traffic.targets.size());
}

void selection() {
	Device device;
	device.add("OWN", 0x3D2A7F, 0.02f, 3050);
	device.add("NOWHERE", 0x222222, 1, 3000).position_valid = false;
	device.traffic.emplace_back();
	display::ViewState shown = device.map();
	CHECK_EQUAL(1u, shown.traffic.targets.size());
	CHECK(shown.traffic.targets[0].own_ship_candidate);

	device.inputs.device_settings.own_address = 0x3D2A7F;
	CHECK_EQUAL(0u, device.map().traffic.targets.size());

	device.adsbee.last_gnss_report.position.fix = adsbee::Fix::none;
	shown = device.map();
	CHECK_EQUAL(1u, shown.traffic.targets.size());
	CHECK_EQUAL(std::string_view("NOWHERE"), shown.traffic.targets[0].callsign);
}

void order() {
	Device device;
	device.inputs.settings.radar_range_nm = 4;
	device.add("FAR", 1, 5, 3000);
	device.add("NEAR", 2, 1, 3000);
	device.add("MID", 3, 2, 3000);
	device.add("NEXT", 4, 1.5f, 3000);
	device.add("GONE", 5, 9, 3000);
	display::ViewState shown = device.map();
	CHECK_EQUAL(4u, shown.traffic.targets.size());
	const char* expected[] = {"NEAR", "NEXT", "MID", "FAR"};
	for (size_t i = 0; i < shown.traffic.targets.size(); i++) {
		CHECK_EQUAL(std::string_view(expected[i]),
					shown.traffic.targets[i].callsign);
	}
	CHECK(!shown.traffic.alert);
	display::Model one_target(std::span(device.targets).first(1));
	shown = device.map(one_target);
	CHECK_EQUAL(1u, shown.traffic.targets.size());
	CHECK_EQUAL(std::string_view("NEAR"), shown.traffic.targets[0].callsign);

	device.adsbee.last_gnss_report.position.fix = adsbee::Fix::none;
	shown = device.map();
	const char* reported[] = {"FAR", "NEAR", "MID", "NEXT"};
	CHECK_EQUAL(4u, shown.traffic.targets.size());
	for (size_t i = 0; i < shown.traffic.targets.size(); i++) {
		CHECK_EQUAL(std::string_view(reported[i]),
					shown.traffic.targets[i].callsign);
	}
	CHECK_EQUAL(0u, shown.traffic.inside);
	CHECK(shown.traffic.targets.front().radar_position ==
		  display::RadarPosition::unknown);
}

void equal_distance_sorts_by_address() {
	for (const bool reverse : {false, true}) {
		Device device;
		const uint32_t first = reverse ? 1 : 3;
		const uint32_t last = reverse ? 3 : 1;
		device.add("FIRST", first, 1, 3000);
		device.add("MIDDLE", 2, 1, 3000);
		device.add("LAST", last, 1, 3000);
		const auto shown = device.map();
		CHECK_EQUAL(3u, shown.traffic.targets.size());
		for (size_t i = 0; i < 3; i++) {
			CHECK_EQUAL(i + 1, shown.traffic.targets[i].address);
		}
	}
}

void tracks() {
	Device device;
	traffic::Target& target = device.add("TRACK", 0x111111, 2, 3000);
	target.longitude = from_own_ship(1, 90).longitude;
	target.direction_valid = target.speed_valid = true;
	target.track_deg = 0;
	target.speed_kt = 120;
	traffic::Tracked& tracked = device.traffic.back();
	for (int age = 0; age < 10; age++) {
		tracked.past[age] = {
			earth::destination(target.latitude, target.longitude,
							   {static_cast<float>(age) * 120 / 3600, 180})
				.latitude,
			target.longitude,
			3000,
			120,
			traffic::Sample::fresh,
			traffic::kFlagPosition | traffic::kFlagSpeed |
				traffic::kFlagBaroAlt};
	}
	display::Target shown = device.map().traffic.targets[0];
	CHECK_EQUAL(10, shown.tail_count);
	CHECK(near(-2, shown.tail[0].right_nm));
	CHECK(near(1, shown.tail[0].ahead_nm));
	CHECK(near(-1.7f, shown.tail[9].right_nm));
	CHECK(near(1, shown.tail[9].ahead_nm));
	CHECK(shown.predicted);
	CHECK_EQUAL(120, shown.speed_kt);
	CHECK_EQUAL(0, shown.turn_dps);

	tracked.past[4].sample = traffic::Sample::none;
	CHECK_EQUAL(4, device.map().traffic.targets[0].tail_count);
	tracked.past[4].sample = traffic::Sample::held;
	CHECK_EQUAL(10, device.map().traffic.targets[0].tail_count);

	target.source = traffic::Source::flarm;
	target.flarm_turn_rate_dps = 6;
	CHECK_EQUAL(6, device.map().traffic.targets[0].turn_dps);

	for (const bool missing_speed : {true, false}) {
		target.speed_valid = !missing_speed;
		target.direction_valid = missing_speed;
		shown = device.map().traffic.targets[0];
		CHECK(!shown.predicted);
		CHECK_EQUAL(10, shown.tail_count);
	}
	target.speed_valid = target.direction_valid = true;
	target.speed_kt = conflicts::minimum_track_speed_kt - 1;
	CHECK(!device.map().traffic.targets[0].predicted);
	target.speed_kt = conflicts::minimum_track_speed_kt;
	CHECK(device.map().traffic.targets[0].predicted);
	target.speed_kt = 120;
}

void add_moving_target(Device& device) {
	auto& target = device.add("TRACK", 1, 1, 3000);
	target.speed_valid = target.direction_valid = true;
	target.speed_kt = 120;
	auto& sample = device.traffic.back().past[0];
	sample.latitude = target.latitude;
	sample.longitude = target.longitude;
	sample.valid_fields = traffic::kFlagPosition;
	sample.sample = traffic::Sample::fresh;
	const auto shown = device.map().traffic.targets[0];
	CHECK_EQUAL(1, shown.tail_count);
	CHECK(shown.predicted);
}

void retained_targets_keep_their_own_history() {
	Device device;
	for (uint32_t i = 0; i < 6; ++i) {
		const auto& target =
			device.add("TRACK", i + 1, 6.0f - static_cast<float>(i), 3000);
		auto& past = device.traffic.back().past;
		for (size_t age = 0; age <= i; ++age) {
			past[age].latitude = target.latitude;
			past[age].longitude = target.longitude;
			past[age].valid_fields = traffic::kFlagPosition;
			past[age].sample =
				age ? traffic::Sample::held : traffic::Sample::fresh;
		}
	}
	auto shown = device.map();
	for (size_t i = 0; i < shown.traffic.targets.size(); ++i) {
		const auto& target = shown.traffic.targets[i];
		CHECK_EQUAL(6u - i, target.address);
		CHECK_EQUAL(target.address, target.tail_count);
		CHECK(near(-target.distance_nm, target.tail[0].right_nm));
		for (size_t age = 1; age < target.tail_count; ++age) {
			CHECK_EQUAL(target.tail[0].right_nm, target.tail[age].right_nm);
			CHECK_EQUAL(target.tail[0].ahead_nm, target.tail[age].ahead_nm);
		}
	}
	device.traffic.back().target.muted = true;
	shown = device.map();
	CHECK_EQUAL(6u, shown.traffic.targets.front().address);
	CHECK_EQUAL(0, shown.traffic.targets.front().tail_count);
}

void track_history_off_hides_track() {
	Device device;
	add_moving_target(device);
	device.inputs.settings.track_history = false;
	const auto shown = device.map().traffic.targets[0];
	CHECK_EQUAL(0, shown.tail_count);
	CHECK(!shown.predicted);
}

void muted_target_hides_track() {
	Device device;
	add_moving_target(device);
	device.traffic.back().target.muted = true;
	const auto shown = device.map().traffic.targets[0];
	CHECK_EQUAL(0, shown.tail_count);
	CHECK(!shown.predicted);
}

void lost_fix_hides_track() {
	Device device;
	add_moving_target(device);
	device.adsbee.last_gnss_report.position.fix = adsbee::Fix::none;
	const auto shown = device.map().traffic.targets[0];
	CHECK_EQUAL(0, shown.tail_count);
	CHECK(!shown.predicted);
}
}

int main() {
	return check::run({
		TEST(battery_states),
		TEST(bands),
		TEST(gnss),
		TEST(health_levels),
		TEST(device_facts),
		TEST(placement),
		TEST(altimeter_inputs),
		TEST(altimeter_setting_survives_unit_change),
		TEST(altitude_filter),
		TEST(target_at_rest_beyond_ring_is_marked),
		TEST(alerting_result_overrides_target_at_rest),
		TEST(conflict_bypasses_altitude_filter_and_sorts_first),
		TEST(same_address_different_source),
		TEST(conflict),
		TEST(inside_ring_precedes_outside_alert),
		TEST(ring_hysteresis),
		TEST(own_transponder),
		TEST(unknown_altitude),
		TEST(selection),
		TEST(order),
		TEST(tracks),
		TEST(retained_targets_keep_their_own_history),
		TEST(relative_altitude_compares_heights_above_the_ellipsoid),
		TEST(climbing_into_target),
		TEST(equal_distance_sorts_by_address),
		TEST(track_history_off_hides_track),
		TEST(muted_target_hides_track),
		TEST(lost_fix_hides_track),
	});
}
