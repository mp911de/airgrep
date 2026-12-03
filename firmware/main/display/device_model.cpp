#include "device_model.hpp"

#include <atomic>
#include <ctime>
#include <memory>
#include <new>
#include <vector>

#include "adsbee/adsbee_link.hpp"
#include "baro/barometer.hpp"
#include "battery/max17048.hpp"
#include "buzzer/buzzer.h"
#include "charger/bq25798.hpp"
#include "daidalus/scheduler.hpp"
#include "display/device_clock.hpp"
#include "display/display_model.hpp"
#include "display/settings_adapter.hpp"
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "events/events.hpp"
#include "i2c_expander/tca9534.hpp"
#include "licenses.hpp"
#include "loop.hpp"
#include "settings/settings.hpp"
#include "system/device_info.h"
#include "system/system.h"
#include "traffic/traffic.hpp"
#include "tz/tz.hpp"
#include "wifi/wifi_ap.hpp"

namespace display {
namespace {
enum ModelPart : uint32_t {
	own_position = 1,
	pressure_altitude = 2,
	traffic = 4,
	settings = 8,
	device = 16,
	altimeter = 32,
};
std::atomic<uint32_t> stale_parts{own_position | pressure_altitude | traffic |
								  settings | device};
constexpr Backlight kBacklight{.adjustable = true};

void on_event(const events::Event& event, void*) {
	switch (event.type) {
		case events::Type::gnss_position:
		case events::Type::fix_lost:
			stale_parts |= own_position;
			break;
		case events::Type::barometer_reading:
			stale_parts |= pressure_altitude;
			break;
		case events::Type::traffic_changed:
			stale_parts |= traffic;
			break;
		case events::Type::display_settings_changed:
			stale_parts |= settings;
			break;
		case events::Type::mode_changed:
		case events::Type::wifi_switch_changed:
		case events::Type::mute_switch_changed:
		case events::Type::health_changed:
		case events::Type::battery_low:
		case events::Type::battery_normal:
		case events::Type::charging_started:
		case events::Type::charging_stopped:
		case events::Type::clock_set:
			stale_parts |= device;
			break;
		default:
			break;
	}
}

std::unique_ptr<Model> model;
traffic::Tracked* nearest_traffic;
conflicts::StateData conflict_state;
battery::StateData battery_state;
charger::StateData charger_state;
expander::StateData expander_state;
wifi::StateData wifi_state;
settings::Settings device_settings;
tz::State time_zone;
bool starting_in_view, installing_in_view;
uint32_t greeting_seed;
std::vector<Zone> zones;
time_t minute_in_view = -1;
Clock clock_in_view;

template <typename T>
T* allocate(size_t count) {
	auto* storage = static_cast<T*>(heap_caps_malloc(
		sizeof(T) * count, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
	for (size_t i = 0; storage && i < count; i++) {
		new (storage + i) T{};
	}
	return storage;
}

void device_settings_changed(esp_err_t) { stale_parts |= device; }

}

esp_err_t subscribe_model() {
	greeting_seed = esp_random();
	auto* targets = allocate<Target>(traffic::kListed);
	nearest_traffic = allocate<traffic::Tracked>(traffic::kListed);
	model = std::unique_ptr<Model>(new (std::nothrow) Model(
		std::span(targets, targets ? traffic::kListed : 0)));
	if (model) {
		model->update(kBacklight);
	}
	return targets && nearest_traffic && model &&
				   events::subscribe(
					   events::mask_for(events::Type::gnss_position,
										events::Type::fix_lost,
										events::Type::barometer_reading,
										events::Type::traffic_changed,
										events::Type::display_settings_changed,
										events::Type::mode_changed,
										events::Type::wifi_switch_changed,
										events::Type::mute_switch_changed,
										events::Type::health_changed,
										events::Type::battery_low,
										events::Type::battery_normal,
										events::Type::charging_started,
										events::Type::charging_stopped,
										events::Type::clock_set),
					   on_event)
			   ? ESP_OK
			   : ESP_ERR_NO_MEM;
}

Actions device_actions() {
	return {
		.set_theme = set_theme,
		.set_track_history = set_track_history,
		.set_symbol_style = set_symbol_style,
		.set_conflict_indicator = set_conflict_indicator,
		.set_radar_range = set_radar_range,
		.set_altitude_filter =
			[](uint16_t feet) {
				device_settings_changed(settings::set_altitude_filter(feet));
			},
		.set_brightness_mode = set_brightness_mode,
		.set_brightness_step =
			[](uint8_t step) {
				set_brightness_step(step, kBacklight.light_sensor);
			},
		.set_pressure_unit = set_pressure_unit,
		.set_time_zone_automatic =
			[](bool on) {
				device_settings_changed(settings::set_tz_detect(on));
			},
		.set_time_zone =
			[](const char* zone) {
				device_settings_changed(settings::set_zone(zone));
			},
		.set_muted =
			[](traffic::TargetId target, bool muted) {
				(void)loop::submit(
					{"mute", [target, muted](loop::Handle, loop::Value&) {
						 (void)traffic::set_muted(target.address, target.source,
												  muted);
						 return loop::Result::done;
					 }});
			},
		.set_own_ship =
			[](uint32_t address) {
				device_settings_changed(settings::set_own_address(address));
			},
		.set_own_callsign =
			[](const char* callsign) {
				device_settings_changed(settings::set_own_callsign(callsign));
			},
		.set_altimeter =
			[](Altimeter entered) {
				model->update(entered);
				stale_parts |= altimeter;
			},
		.click =
			[] {
				(void)loop::submit({"click", [](loop::Handle, loop::Value&) {
										if (!buzzer_state().playing) {
											(void)buzzer_play("short", 0);
										}
										return loop::Result::done;
									}});
			},
	};
}

const ViewState* update_model(bool starting, bool installing) {
	const int64_t now_us = esp_timer_get_time();
	uint32_t parts = stale_parts.exchange(0);
	const time_t now = time(nullptr);
	if (now / 60 != minute_in_view || starting != starting_in_view ||
		installing != installing_in_view) {
		minute_in_view = now / 60;
		starting_in_view = starting;
		installing_in_view = installing;
		parts |= device;
	}
	bool changed = parts != 0;
	if (parts & (own_position | traffic)) {
		const adsbee::State receiver = adsbee::State::copy();
		const adsbee::Gnss& own = receiver.gnss_at(now_us);
		if (parts & traffic) {
			uint16_t present = 0;
			const size_t count = traffic::nearest(own, nearest_traffic,
												  traffic::kListed, present)
									 .value_or(0);
			model->update(
				std::span<const traffic::Tracked>(nearest_traffic, count));
		}
		if (parts & own_position) {
			model->update(own.position);
			model->update(receiver, now_us);
		}
	}
	if (parts & pressure_altitude) {
		model->update(usable_reading(barometer::State::copy(), now_us));
	}
	if (parts & settings) {
		model->update(settings_in_use());
	}
	if (const conflicts::State state = conflicts::State::copy();
		state.revision != conflict_state.revision) {
		conflict_state = state;
		ConflictResults results{.alerting_results =
									std::span(conflict_state.results)
										.first(conflict_state.result_count)};
		conflicts::show(conflict_state, results);
		model->update(results);
		changed = true;
	}
	if (const Clock clock = device_clock(now); clock != clock_in_view) {
		clock_in_view = clock;
		model->update(clock_in_view);
		changed = true;
	}
	if (parts & device) {
		battery_state = battery::State::copy();
		charger_state = charger::State::copy();
		expander_state = expander::State::copy();
		wifi_state = wifi::State::copy();
		device_settings = settings::copy();
		time_zone = tz::State::copy();
		if (const tz_table* table = tz::mounted_table()) {
			list_zones(*table, now, zones);
		}
		model->update(TimeZones{.automatic = device_settings.tz_detect != 0,
								.in_use = device_settings.tz_detect
											  ? time_zone.detected_iana_zone
											  : device_settings.zone,
								.detected = time_zone.detected_iana_zone,
								.zones = zones});
		model->update(ViewInputs{.battery = battery_state,
								 .charger = charger_state,
								 .expander = expander_state,
								 .wifi = wifi_state,
								 .health = system_health(),
								 .mode = system_mode(),
								 .starting = starting,
								 .installing = installing,
								 .device_name = device_board_name(),
								 .version = esp_app_get_description()->version,
								 .device_id = device_info()->device_id,
								 .greeting = greeting_seed,
								 .licenses = kLicenses});
		model->update(device_settings);
	}
	return changed ? &model->view_state() : nullptr;
}
}
