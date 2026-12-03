#include "view.hpp"

#include <algorithm>
#include <chrono>
#include <deque>
#include <format>
#include <memory>
#include <utility>

#include "conflicts.hpp"
#include "device/inspect.hpp"
#include "display/display.hpp"
#include "display/display_model.hpp"
#include "display/settings.hpp"
#include "licenses.hpp"
#include "settings/settings_model.hpp"
#include "variant.hpp"
#include "zones.hpp"

namespace remote::view {
namespace {
constexpr size_t kRecentActionsKept = 16;
const char* name(conflicts::Level level) {
	switch (level) {
		case conflicts::Level::other:
			return "other";
		case conflicts::Level::proximate:
			return "proximate";
		case conflicts::Level::advisory:
			return "advisory";
		case conflicts::Level::alert:
			return "alert";
	}
	return "unknown";
}

struct State {
	display::UiSettings ui_settings;
	bool device_accepts_ui_settings = false;
	bool ui_settings_changed = false;
	settings::Settings device_settings = settings::defaults();
	bool device_settings_changed = false;
	std::vector<Conversation::Mute> mutes_to_send;
	display::Backlight backlight;
	device::DeviceState picture;
	uint64_t connection_id = 0;
	enum class AwaitedSettings {
		none,
		display,
		device
	} awaited_settings = AwaitedSettings::none;
	std::string serial, display_device_id;
	std::chrono::sys_days day;
	std::deque<std::string> recent_actions;
	std::string last_detected_zone;
	display::Clock clock;
	bool starting = true;
	bool installing = false;
	bool clicked = false;
	uint32_t greeting = 0;
	std::vector<display::Target> targets =
		std::vector<display::Target>(traffic::kMaxTargets);
	std::unique_ptr<Conflicts> conflicts;
	conflicts::StateData conflict_state;

	display::Model model{targets};
	std::string explained;
};

State& state() {
	static State instance;
	return instance;
}

bool poll_conflicts(bool inputs_changed) {
	auto& s = state();
	if (!s.conflicts || s.starting) {
		return false;
	}
	if (inputs_changed) {
		const conflicts::ConflictInput sample{
			s.picture.states.adsbee, s.picture.traffic_listing.nearest_targets,
			s.picture.states.barometer,
			device::end_of_uptime_second_us(s.picture.hello),
			s.device_settings.own_address};
		s.conflicts->alert(sample, s.ui_settings.conflict_indicator);
	}
	return s.conflicts->take_latest(s.conflict_state);
}

std::optional<uint8_t> busiest_core(const usb::protocol::Hello& hello) {
	std::optional<uint8_t> busiest;
	for (uint8_t core : {hello.cpu_core0, hello.cpu_core1}) {
		if (core != AIRGREP_CPU_UNAVAILABLE && (!busiest || core > *busiest)) {
			busiest = core;
		}
	}
	return busiest;
}

const char* name(conflicts::BandRegion region) {
	switch (region) {
		case conflicts::BandRegion::preventive:
			return "preventive";
		case conflicts::BandRegion::corrective:
			return "corrective";
		case conflicts::BandRegion::warning:
			return "warning";
		case conflicts::BandRegion::recovery:
			return "recovery";
	}
	return "unknown";
}

void explain(std::string& text, const char* of,
			 std::span<const conflicts::Band> bands) {
	for (const conflicts::Band& band : bands) {
		text += std::format("{} band {:.0f} to {:.0f} relative to own  {}\n",
							of, band.from, band.to, name(band.region));
	}
}

const char* list_status(const display::RelativeTarget& relative,
						const display::Target* listed_target) {
	if (relative.exclusion_reason) {
		using enum display::ExclusionReason;
		switch (*relative.exclusion_reason) {
			case no_report:
				return "empty report";
			case own_ship:
				return "hidden, own ship";
			case no_position:
				return "hidden, no target position";
			case altitude_filter:
				return "hidden by the altitude filter";
		}
	}
	if (!listed_target) {
		return "omitted, target list full";
	}
	switch (listed_target->radar_position) {
		case display::RadarPosition::unknown:
			return "listed, radar position unknown";
		case display::RadarPosition::inside_ring:
			return "listed, inside the ring";
		case display::RadarPosition::beyond_ring:
			return listed_target->show_beyond_ring_marker
					   ? "listed, beyond the ring, marked"
					   : "listed, beyond the ring, unmarked";
	}
	return "unknown";
}

std::string explain(const device::DeviceState& picture, int64_t now_us,
					const display::ViewState& view_state) {
	const adsbee::Gnss& own = picture.states.adsbee.gnss_at(now_us);
	const std::span<const traffic::Tracked> reports =
		picture.traffic_listing.nearest_targets;
	std::string text = std::format(
		"== Display\nclock {:02}:{:02} {}\nrange {} NM  altitude filter {} ft  "
		"tracks {}  own address {}\nown ship: {}  speed {:.1f} kt  track "
		"{:.1f}\nlisted {} of {} reports, {} inside the ring\nconflict "
		"indicator {}  bands: track {}  altitude {}  speed {}\n",
		view_state.clock.hour, view_state.clock.minute,
		view_state.clock.zone_abbreviation, view_state.settings.radar_range_nm,
		view_state.altitude_filter_ft,
		view_state.settings.track_history ? "on" : "off",
		view_state.own_ship.address == settings::kNoAddress
			? "none"
			: std::format("{:06X}", view_state.own_ship.address),
		view_state.gnss.fix == adsbee::Fix::none ? "no fix" : "fix",
		own.position.speed_kt, own.position.track_deg,
		view_state.traffic.targets.size(), reports.size(),
		view_state.traffic.inside,
		view_state.settings.conflict_indicator ? "on" : "off",
		view_state.traffic.track_bands.size(),
		view_state.traffic.altitude_bands.size(),
		view_state.traffic.speed_bands.size());
	explain(text, "track", view_state.traffic.track_bands);
	explain(text, "altitude", view_state.traffic.altitude_bands);
	explain(text, "speed", view_state.traffic.speed_bands);
	for (size_t i = 0; i < reports.size(); i++) {
		const traffic::Target& report = reports[i].target;
		const display::RelativeTarget relative =
			state().model.relate_to_own_ship(i);
		const auto listed_target = std::ranges::find_if(
			view_state.traffic.targets, [&](const display::Target& target) {
				return target.address == report.address &&
					   target.source == report.source;
			});
		std::string conflict;
		if (relative.conflict) {
			conflict = relative.conflict->level == conflicts::Level::other
						   ? ", no conflict"
						   : std::format(
								 ", {} in {} s", name(relative.conflict->level),
								 relative.conflict->within_s.value_or(0));
		}
		text += std::format(
			"{:<8} {:06X}  {}{}\n  {}  altitude {}  speed {}\n",
			report.callsign[0] ? report.callsign : "-", report.address,
			list_status(relative,
						listed_target == view_state.traffic.targets.end()
							? nullptr
							: &*listed_target),
			conflict,
			relative.position ? std::format("{:.2f} NM at {:05.1f} true",
											relative.position->distance_nm,
											relative.position->true_bearing_deg)
							  : "not placed",
			relative.relative_altitude_ft
				? std::format("{:+} ft", *relative.relative_altitude_ft)
				: "unknown",
			report.speed_valid ? std::format("{} kt", report.speed_kt)
							   : "unknown");
	}
	return text;
}

void refresh() {
	const device::DeviceState& picture = state().picture;
	const int64_t now_us = device::end_of_uptime_second_us(picture.hello);
	const adsbee::Gnss& gnss = picture.states.adsbee.gnss_at(now_us);
	const int64_t utc_s =
		gnss.utc_known
			? state().day.time_since_epoch().count() * int64_t{86400} +
				  int64_t{gnss.utc_hour} * 3600 +
				  int64_t{gnss.utc_minute} * 60 + gnss.utc_second
			: std::chrono::floor<std::chrono::seconds>(
				  std::chrono::system_clock::now())
				  .time_since_epoch()
				  .count();
	if (gnss.position.fix != adsbee::Fix::none) {
		const char* zone =
			zones::at(gnss.position.latitude, gnss.position.longitude);
		if (zone[0]) {
			state().last_detected_zone = zone;
		}
	}
	const settings::Settings& device_settings = state().device_settings;
	const char* zone_in_use = device_settings.tz_detect
								  ? state().last_detected_zone.c_str()
								  : device_settings.zone;
	const adsbee::StateData& receiver = picture.states.adsbee;
	const barometer::StateData& barometer = picture.states.barometer;
	display::Model& model = state().model;
	model.update(picture.traffic_listing.nearest_targets);
	model.update(gnss.position);
	model.update(receiver, now_us);
	model.update(display::usable_reading(barometer, now_us));
	model.update(state().ui_settings);
	display::ConflictResults conflicts{
		.alerting_results = std::span(state().conflict_state.results)
								.first(state().conflict_state.result_count)};
	conflicts::show(state().conflict_state, conflicts);
	model.update(conflicts);
	state().clock = zones::local(zone_in_use, utc_s);
	model.update(state().clock);
	model.update(
		display::TimeZones{.automatic = device_settings.tz_detect != 0,
						   .in_use = zone_in_use,
						   .detected = state().last_detected_zone.c_str(),
						   .zones = zones::zones(utc_s)});
	model.update(display::ViewInputs{
		.battery = picture.states.battery,
		.charger = picture.states.charger,
		.expander = picture.states.expander,
		.wifi = picture.states.wifi,
		.health = picture.hello.health,
		.busiest_core_percent = busiest_core(picture.hello),
		.mode = static_cast<power_mode_t>(picture.hello.mode),
		.starting = state().starting,
		.installing = state().installing,
		.device_name = picture.hello.board,
		.version = picture.hello.firmware_version,
		.device_id = state().display_device_id.c_str(),
		.greeting = state().greeting,
		.licenses = display::kLicenses});
	model.update(device_settings);
	model.update(state().backlight);
	const display::ViewState& view_state = model.view_state();
	state().explained = explain(picture, now_us, view_state);
	for (const std::string& action : state().recent_actions) {
		state().explained += "asked " + action + "\n";
	}
	display::update(view_state);
}

void change_device_settings(auto edit) {
	settings::Settings changed = state().device_settings;
	edit(changed);
	if (settings::valid(changed)) {
		state().device_settings = changed;
		state().device_settings_changed = true;
	}
}

void note(std::string action) {
	state().recent_actions.push_back(std::move(action));
	if (state().recent_actions.size() > kRecentActionsKept) {
		state().recent_actions.pop_front();
	}
}
}

display::Actions actions() {
	return {
		.set_theme =
			[](display::Theme theme) {
				note(std::format("set_theme {}", std::to_underlying(theme)));
				state().ui_settings.theme = theme;
				state().ui_settings_changed = true;
				refresh();
			},
		.set_track_history =
			[](bool on) {
				note(std::format("set_track_history {:d}", on));
				state().ui_settings.track_history = on;
				state().ui_settings_changed = true;
				refresh();
			},
		.set_symbol_style =
			[](display::SymbolStyle style) {
				note(std::format("set_symbol_style {}",
								 std::to_underlying(style)));
				state().ui_settings.symbol_style = style;
				state().ui_settings_changed = true;
				refresh();
			},
		.set_conflict_indicator =
			[](bool on) {
				note(std::format("set_conflict_indicator {:d}", on));
				state().ui_settings.conflict_indicator = on;
				state().ui_settings_changed = true;
				poll_conflicts(true);
				refresh();
			},
		.set_radar_range =
			[](uint8_t range_nm) {
				note(std::format("set_radar_range {}", range_nm));
				if (std::ranges::contains(display::RANGES_NM, range_nm)) {
					state().ui_settings.radar_range_nm = range_nm;
					state().ui_settings_changed = true;
					refresh();
				}
			},
		.set_altitude_filter =
			[](uint16_t feet) {
				note(std::format("set_altitude_filter {}", feet));
				change_device_settings([feet](settings::Settings& settings) {
					settings.altitude_filter_ft = feet;
				});
				refresh();
			},
		.set_brightness_mode =
			[](display::BrightnessMode mode) {
				note(std::format("set_brightness_mode {}",
								 std::to_underlying(mode)));
				state().ui_settings.brightness_mode = mode;
				state().ui_settings_changed = true;
				refresh();
			},
		.set_brightness_step =
			[](uint8_t step) {
				note(std::format("set_brightness_step {}", step));
				state().ui_settings.brightness_step_in_use(
					state().backlight.light_sensor) = step;
				state().ui_settings_changed = true;
				refresh();
			},
		.set_pressure_unit =
			[](display::PressureUnit unit) {
				note(std::format("set_pressure_unit {}",
								 std::to_underlying(unit)));
				state().ui_settings.pressure_unit = unit;
				state().ui_settings_changed = true;
				refresh();
			},
		.set_time_zone_automatic =
			[](bool on) {
				note(std::format("set_time_zone_automatic {:d}", on));
				change_device_settings([on](settings::Settings& settings) {
					settings::set_tz_detect(settings, on,
											state().last_detected_zone.c_str());
				});
				refresh();
			},
		.set_time_zone =
			[](const char* zone) {
				note(std::format("set_time_zone {}", zone[0] ? zone : "UTC"));
				change_device_settings([zone](settings::Settings& settings) {
					(void)settings::set_zone(settings, zone);
				});
				refresh();
			},
		.set_muted =
			[](traffic::TargetId id, bool muted) {
				auto [address, source] = id;
				note(std::format("{} {:06X}", muted ? "mute" : "unmute",
								 address));
				state().mutes_to_send.push_back({address, source, muted});
				refresh();
			},
		.set_own_ship =
			[](uint32_t address) {
				note(address == settings::kNoAddress
						 ? "set_own_ship none"
						 : std::format("set_own_ship {:06X}", address));
				change_device_settings([address](settings::Settings& settings) {
					settings.own_address = address;
				});
				poll_conflicts(true);
				refresh();
			},
		.set_own_callsign =
			[](const char* callsign) {
				note(std::format("set_own_callsign {}", callsign));
				change_device_settings([callsign](
										   settings::Settings& settings) {
					(void)settings::assign(settings, "own_callsign", callsign);
				});
				refresh();
			},
		.set_altimeter =
			[](display::Altimeter altimeter) {
				note(std::format(
					"set_altimeter {} {}", std::to_underlying(altimeter.mode),
					altimeter.setting
						? std::format(
							  "{} {}", altimeter.setting->value,
							  std::to_underlying(altimeter.setting->unit))
						: "none"));
				state().model.update(altimeter);
				refresh();
			},
		.click = [] { state().clicked = true; }};
}

void follow(Connection& connection, const std::string& serial,
			uint32_t greeting_seed, display::Backlight backlight) {
	state().backlight = backlight;
	if (const auto day = connection.day(); day != state().day) {
		state().day = day;
		if (state().connection_id == connection.id()) {
			refresh();
		}
	}
	if (connection.id() == state().connection_id && !state().installing &&
		connection.entering_bootloader()) {
		state().installing = true;
		refresh();
	}
	const Connection::Status status = connection.status();
	if (status.phase == AIRGREP_ENDED) {
		if (connection.id() == state().connection_id) {
			state().conflicts.reset();
		}
		return;
	}
	if (status.phase != AIRGREP_CONNECTED || !status.supports_component_reads) {
		return;
	}
	if (serial != state().serial) {
		state().ui_settings = {};
		state().device_settings = settings::defaults();
		state().serial = serial;
		state().last_detected_zone.clear();
		state().recent_actions.clear();
		state().display_device_id = "airgrep-" + serial;
	}
	bool conflicts_restarted = false;
	if (connection.id() != state().connection_id) {
		state().connection_id = connection.id();
		state().greeting = greeting_seed;
		state().picture = {};
		state().picture.hello = status.hello;
		state().starting = true;
		state().installing = false;
		state().conflicts = std::make_unique<Conflicts>();
		state().conflict_state = {};
		state().device_accepts_ui_settings = false;
		state().ui_settings_changed = false;
		state().device_settings_changed = false;
		state().model = display::Model(state().targets);
		connection.read_settings(display::kSettingsKey);
		state().awaited_settings = State::AwaitedSettings::display;
		refresh();
	} else if (!state().conflicts) {
		state().conflicts = std::make_unique<Conflicts>();
		conflicts_restarted = true;
	}
	const auto answered =
		state().awaited_settings == State::AwaitedSettings::none
			? std::nullopt
			: connection.settings_read();
	if (answered &&
		state().awaited_settings == State::AwaitedSettings::device) {
		state().awaited_settings = State::AwaitedSettings::none;
		settings::Settings read{};
		if (settings::decode(answered->data(), answered->size(), read)) {
			state().device_settings = read;
			poll_conflicts(true);
			refresh();
		}
	} else if (const auto& bytes = answered) {
		state().awaited_settings = State::AwaitedSettings::device;
		connection.read_settings(settings::kNvsKey);
		if (const auto read = display::UiSettings::decode(*bytes)) {
			state().ui_settings = *read;
			state().device_accepts_ui_settings = true;
			poll_conflicts(true);
			refresh();
		}
	}
	if (state().device_accepts_ui_settings && state().ui_settings_changed) {
		const auto bytes = device::bytes_of(state().ui_settings);
		connection.write_settings(display::kSettingsKey,
								  {bytes.begin(), bytes.end()});
		state().ui_settings_changed = false;
	}
	if (state().awaited_settings == State::AwaitedSettings::none &&
		state().device_settings_changed) {
		const auto bytes = device::bytes_of(state().device_settings);
		connection.write_settings(settings::kNvsKey,
								  {bytes.begin(), bytes.end()});
		state().device_settings_changed = false;
	}
	for (const Conversation::Mute& mute :
		 std::exchange(state().mutes_to_send, {})) {
		connection.set_muted(mute.address, mute.source, mute.muted);
	}
	const bool new_picture = connection.take_new_picture(state().picture);
	if (new_picture) {
		state().starting = false;
	}
	if (poll_conflicts(new_picture || conflicts_restarted) || new_picture) {
		refresh();
	}
}

void stop_conflict_work() { state().conflicts.reset(); }

bool wait_for_conflicts(uint32_t timeout_ms) {
	return !state().conflicts || state().conflicts->loop().wait_idle(
									 std::chrono::milliseconds(timeout_ms));
}

bool muted() { return state().picture.states.expander.input.mute; }

bool clicked() { return std::exchange(state().clicked, false); }

const std::string& explained() { return state().explained; }
}
