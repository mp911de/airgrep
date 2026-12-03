#include <string>
#include <string_view>
#include <utility>

#include "screen.hpp"
#include "system/health.hpp"

namespace display::screen {
namespace {
constexpr uint32_t BLINK_HALF_MS = 1000;
constexpr uint32_t PULSE_MS = 2000;
constexpr int32_t PULSE_STEPS = 12;

int32_t gps_symbol(const ViewState& model) {
	if (model.health.bits & (health::kAdsbeeTimeout | health::kGnss)) {
		return 5;
	}
	if (model.health.bits & health::kAdsbee) {
		return 0;
	}
	if (model.health.bits & health::kAntennaShort) {
		return 3;
	}
	if (model.health.bits & health::kGnssAntennaOpen) {
		return 4;
	}
	return static_cast<int32_t>(model.gnss.fix);
}

void blink(lv_timer_t*) {
	const bool alert = lv_subject_get_int(subject_alert) != 0;
	lv_subject_set_int(subject_alert_phase,
					   alert && lv_subject_get_int(subject_alert_phase) == 0);
}

void fade_search(void* symbol, int32_t step) {
	lv_obj_set_style_image_opa(
		static_cast<lv_obj_t*>(symbol),
		static_cast<lv_opa_t>(LV_OPA_COVER * step / PULSE_STEPS), 0);
}

void pulse_while_searching(lv_observer_t* observer, lv_subject_t* symbol) {
	auto* search = static_cast<lv_obj_t*>(lv_observer_get_target(observer));
	lv_anim_delete(search, fade_search);
	fade_search(search, PULSE_STEPS);
	if (lv_subject_get_int(symbol) != 0) {
		return;
	}
	lv_anim_t pulse;
	lv_anim_init(&pulse);
	lv_anim_set_var(&pulse, search);
	lv_anim_set_exec_cb(&pulse, fade_search);
	lv_anim_set_values(&pulse, PULSE_STEPS, PULSE_STEPS / 4);
	lv_anim_set_duration(&pulse, PULSE_MS / 2);
	lv_anim_set_reverse_duration(&pulse, PULSE_MS / 2);
	lv_anim_set_repeat_count(&pulse, LV_ANIM_REPEAT_INFINITE);
	lv_anim_set_path_cb(&pulse, lv_anim_path_ease_in_out);
	lv_anim_start(&pulse);
}

std::string wifi_qr_escape(std::string_view text) {
	std::string escaped;
	escaped.reserve(text.size());
	for (const char c : text) {
		if (c == '\\' || c == ';' || c == ',' || c == ':' || c == '"') {
			escaped.push_back('\\');
		}
		escaped.push_back(c);
	}
	return escaped;
}

void show_wifi(const ViewState& model) {
	const char* network = model.wifi.network ? model.wifi.network : "";
	const char* password = model.wifi.password ? model.wifi.password : "";
	const bool changed_network = publish_text(subject_wifi_network, network);
	const bool changed_password = publish_text(subject_wifi_password, password);
	if (changed_network || changed_password) {
		const std::string escaped_network = wifi_qr_escape(network);
		const std::string escaped_password = wifi_qr_escape(password);
		lv_subject_snprintf(subject_wifi_join, "WIFI:T:WPA;S:%s;P:%s;;",
							escaped_network.c_str(), escaped_password.c_str());
	}
}

void show_battery(const ViewState& model) {
	const bool present = model.battery.status != charger::BatteryStatus::absent;
	lv_subject_set_int(subject_battery_state,
					   static_cast<int32_t>(model.battery.status));
	lv_subject_set_int(subject_battery, present ? model.battery.percent : 0);
	lv_subject_set_int(subject_battery_fill,
					   present ? (P32 * model.battery.percent + 50) / 100 : 0);
	if (present && model.battery.remaining_min) {
		lv_subject_snprintf(subject_battery_remaining, "%u:%02u h",
							*model.battery.remaining_min / 60u,
							*model.battery.remaining_min % 60u);
	} else {
		lv_subject_copy_string(subject_battery_remaining, "–");
	}
}
}

void create_status() {
	lv_subject_add_observer_obj(subject_gps_symbol, pulse_while_searching,
								lv_obj_find_by_name(home, "gps_search"),
								nullptr);
	lv_timer_create(blink, BLINK_HALF_MS, nullptr);
}

void show_status(const ViewState& model) {
	lv_subject_set_int(subject_antenna, static_cast<int32_t>(model.gnss.antenna));
	lv_subject_set_int(subject_health,
					   std::to_underlying(health::severity(model.health.bits)));
	const int32_t symbol = gps_symbol(model);
	lv_subject_set_int(subject_gps, static_cast<int32_t>(model.gnss.fix));
	lv_subject_set_int(subject_gps_symbol, symbol);
	lv_subject_set_int(subject_satellites, model.gnss.satellites);
	lv_subject_set_int(
		subject_signal,
		symbol == 5 ? -1 : std::to_underlying(model.gnss.signal_quality));
	lv_subject_snprintf(subject_time, "%02u:%02u", model.clock.hour, model.clock.minute);
	lv_subject_copy_string(subject_time_zone, model.clock.zone_abbreviation);
	lv_subject_set_int(subject_alert, model.traffic.alert);
	lv_subject_set_int(subject_wifi, model.wifi.on);
	lv_subject_set_int(subject_muted, model.muted);
	show_battery(model);
	show_wifi(model);
}
}
