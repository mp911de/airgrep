#include <algorithm>
#include <cctype>
#include <cstdio>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "screen.hpp"
#include "system/health.hpp"

namespace display::screen {
namespace {
lv_obj_t* license_rows;
std::span<const License> licenses;

void license_chosen(lv_event_t* event) {
	const License& license =
		licenses[reinterpret_cast<uintptr_t>(lv_event_get_user_data(event))];
	lv_label_set_text(find("page_license", "bar_title"), license.component);
	lv_label_set_text_static(find("page_license", "license_text"),
							 license.text);
	navigate(LICENSE);
}

void show_licenses(const ViewState& model) {
	if (licenses.data() == model.licenses.data() &&
		lv_obj_get_child_count(license_rows) == model.licenses.size()) {
		return;
	}
	licenses = model.licenses;
	lv_obj_clean(license_rows);
	for (size_t i = 0; i < licenses.size(); i++) {
		lv_obj_t* row =
			license_row_create(license_rows, licenses[i].component,
							   licenses[i].spdx_id, i + 1 < licenses.size());
		on_tap(row, license_chosen, reinterpret_cast<void*>(i));
	}
}

struct Wording {
	uint32_t health_bit;
	const char* label_tag;
	const char* state_tag;
};

constexpr Wording health_messages_by_priority[] = {
	{health::kRequiredI2cDeviceMissing, "i2c", "unresponsive"},
	{health::kAdsbeeTimeout, "adsbee", "unresponsive"},
	{health::kAdsbee, "adsbee", "waiting_for_data"},
	{health::kGnss, "gps_receiver", "unresponsive"},
	{health::kAntennaShort, "gps_antenna", "antenna_short"},
	{health::kChargerOvervoltage, "charger", "overvoltage"},
	{health::kChargerOverheated, "charger", "overheated"},
	{health::kBatteryOverheated, "battery", "overheated"},
	{health::kConflictEngine, "traffic_engine", "unresponsive"},
	{health::kGnssAntennaOpen, "gps_antenna", "antenna_disconnected"},
	{health::kGnssBackupBattery, "gps_receiver", "backup_battery"},
	{health::kBarometer, "barometer", "unresponsive"},
	{health::kGauge, "battery", "unresponsive"},
	{health::kUsbC, "usb_c", "unresponsive"},
	{health::kBatteryLow, "battery", "battery_low"},
	{health::kBatteryCold, "battery", "too_cold"},
	{health::kMemory, "memory", "oom"},
	{health::kCpu, "cpu", nullptr},
};

bool case_insensitive_less(const char* left, const char* right) {
	for (; *left && *right; left++, right++) {
		const int difference = std::tolower(static_cast<unsigned char>(*left)) -
							   std::tolower(static_cast<unsigned char>(*right));
		if (difference != 0) {
			return difference < 0;
		}
	}
	return !*left && *right;
}

struct {
	bool drawn = false;
	uint32_t health_bits{};
	std::optional<uint8_t> cpu_percent;
	std::string language;
	std::vector<lv_obj_t*> rows;
} health_shown;

void show_health(const ViewState& model) {
	const char* language = lv_translation_get_language();
	const bool cpu = model.health.bits & health::kCpu;
	if (health_shown.drawn && health_shown.health_bits == model.health.bits &&
		health_shown.language == language &&
		(!cpu || health_shown.cpu_percent == model.health.busiest_core_percent)) {
		return;
	}
	health_shown.drawn = true;
	health_shown.health_bits = model.health.bits;
	health_shown.cpu_percent = model.health.busiest_core_percent;
	health_shown.language = language;

	std::vector<const Wording*> found;
	for (const auto& message : health_messages_by_priority) {
		if ((model.health.bits & message.health_bit) &&
			std::ranges::none_of(found, [&](const Wording* previous) {
				return std::string_view(previous->label_tag) ==
					   message.label_tag;
			})) {
			found.push_back(&message);
		}
	}
	std::ranges::sort(found, [](const Wording* left, const Wording* right) {
		return case_insensitive_less(lv_tr(left->label_tag),
									 lv_tr(right->label_tag));
	});
	lv_obj_t* rows =
		lv_obj_find_by_name(find("page_system", "health_list"), "rows");
	lv_obj_set_hidden(lv_obj_find_by_name(rows, "all_systems"), !found.empty());
	while (health_shown.rows.size() < found.size()) {
		health_shown.rows.push_back(cause_row_create(rows, "", "", true));
	}
	for (size_t i = 0; i < health_shown.rows.size(); i++) {
		lv_obj_t* row = health_shown.rows[i];
		lv_obj_set_hidden(row, i >= found.size());
		if (i >= found.size()) {
			continue;
		}
		const Wording& wording = *found[i];
		char load[8];
		const char* state = wording.state_tag ? lv_tr(wording.state_tag) : "–";
		if (wording.health_bit == health::kCpu && model.health.busiest_core_percent) {
			(void)std::snprintf(
				load, sizeof(load), "%u %%",
				static_cast<unsigned>(*model.health.busiest_core_percent));
			state = load;
		}
		const bool failure =
			health::severity(wording.health_bit) == health::Severity::failure;
		lv_obj_t* failed = lv_obj_find_by_name(row, "failure");
		lv_obj_t* caution = lv_obj_find_by_name(row, "caution");
		lv_label_set_text(lv_obj_find_by_name(row, "label"),
						  lv_tr(wording.label_tag));
		lv_label_set_text(failed, state);
		lv_label_set_text(caution, state);
		lv_obj_set_hidden(failed, !failure);
		lv_obj_set_hidden(caution, failure);
		show_separator(row, i + 1 < found.size());
	}
}

template <typename Value>
void ask(void (*action)(Value), int32_t chosen) {
	action(static_cast<Value>(chosen));
}

template <auto action>
void bind_choice(lv_obj_t* control, lv_subject_t* subject) {
	lv_obj_add_event_cb(
		control,
		[](lv_event_t* event) {
			auto* value =
				static_cast<lv_subject_t*>(lv_event_get_user_data(event));
			const int32_t chosen = lv_subject_get_int(value);
			if (chosen != lv_subject_get_previous_int(value)) {
				ask(actions.*action, chosen);
			}
		},
		LV_EVENT_CLICKED, subject);
}

static_assert(kBrightnessSteps == 10 && kBrightnessNeutralStep == 5,
			  "ui/components/stepper_brightness.xml draws ten steps and marks "
			  "the fifth");

int32_t brightness_rows(const ViewState& model) {
	if (!model.backlight.adjustable) {
		return 0;
	}
	return model.backlight.light_sensor ? 2 : 1;
}
}

void create_system_page() {
	licenses = {};
	health_shown = {};
	bind_choice<&Actions::set_theme>(find("page_system", "light"),
									 subject_theme_dark);
	bind_choice<&Actions::set_theme>(find("page_system", "dark"),
									 subject_theme_dark);
	bind_choice<&Actions::set_symbol_style>(find("page_system", "planes"),
											subject_symbol_style);
	bind_choice<&Actions::set_symbol_style>(find("page_system", "simple"),
											subject_symbol_style);
	bind_choice<&Actions::set_track_history>(
		find("page_system", "track_history"), subject_track_history);
	bind_choice<&Actions::set_track_history>(lv_obj_find_by_name(home, "track"),
											 subject_track_history);
	bind_choice<&Actions::set_conflict_indicator>(
		find("page_system", "conflict_indicator"), subject_conflict_indicator);
	bind_choice<&Actions::set_time_zone_automatic>(
		find("page_system", "time_zone_automatic"),
		subject_time_zone_automatic);
	bind_choice<&Actions::set_brightness_mode>(
		find("page_system", "brightness_automatic"),
		subject_brightness_automatic);
	for (const char* button : {"brightness_down", "brightness_up"}) {
		bind_choice<&Actions::set_brightness_step>(find("page_system", button),
												   subject_brightness_step);
	}
	license_rows =
		lv_obj_find_by_name(find("page_licenses", "license_list"), "rows");
	lv_obj_t* to_licenses = find("page_system", "licenses");
	lv_obj_set_clickable(to_licenses, true);
	on_tap(to_licenses, [](lv_event_t*) { navigate(LICENSES); }, nullptr);
}

void show_system_page(const ViewState& model) {
	const UiSettings& settings = model.settings;
	lv_subject_set_int(subject_track_history, settings.track_history);
	lv_subject_set_int(subject_symbol_style,
					   std::to_underlying(settings.symbol_style));
	lv_subject_set_int(subject_conflict_indicator, settings.conflict_indicator);
	lv_subject_set_int(subject_time_zone_automatic, model.time_zones.automatic);
	lv_subject_set_int(subject_brightness_rows, brightness_rows(model));
	lv_subject_set_int(subject_brightness_automatic,
					   settings.brightness_mode_in_use(model.backlight.light_sensor) ==
						   BrightnessMode::automatic);
	lv_subject_set_int(subject_brightness_step,
					   settings.brightness_step_in_use(model.backlight.light_sensor));
	lv_subject_copy_string(subject_device_id, model.device.id);
	lv_subject_copy_string(subject_version, model.device.version);
	show_health(model);
	show_licenses(model);
}
}
