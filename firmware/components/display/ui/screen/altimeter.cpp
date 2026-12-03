#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <utility>

#include "earth/altimeter.hpp"
#include "screen.hpp"
#include "widgets/entry_field/entry_field.h"
#include "widgets/keyboard/keyboard.h"
#include "widgets/traffic_types.h"

namespace display::screen {
namespace {
using earth::AltimeterMode;
using earth::AltimeterSetting;

constexpr AltimeterMode MODES[] = {AltimeterMode::qnh, AltimeterMode::qfe,
								   AltimeterMode::std};
constexpr const char* MODE_NAMES[] = {"QNH", "QFE", "STD"};
constexpr const char* SUGGESTIONS[] = {"suggest_qnh", "suggest_qfe",
									   "suggest_std"};
constexpr auto SETTING_PLACES = static_cast<uint32_t>(
	AltimeterSetting::valid_range(PressureUnit::hpa).most_digits);

struct {
	Altimeter altimeter;
	AltimeterMode shown_mode = AltimeterMode::std;
	PressureUnit unit = PressureUnit::hpa;
	std::optional<float> pressure_hpa;
	std::optional<float> gnss_msl_ft;
} shown;

void save_altimeter_setting(const char* draft);
bool altimeter_can_save();
void show_altitude_readout();
Entry altimeter_setting{.page = ALTIMETER,
						.page_name = "page_altimeter",
						.row_name = nullptr,
						.places = SETTING_PLACES,
						.min_length = 0,
						.save = save_altimeter_setting,
						.can_save = altimeter_can_save,
						.typed_key = show_altitude_readout};

bool in_inhg() { return shown.unit == PressureUnit::inhg; }

size_t index(AltimeterMode mode) { return std::to_underlying(mode); }

std::optional<AltimeterSetting> setting_in_use() {
	if (!shown.altimeter.setting) {
		return std::nullopt;
	}
	return shown.altimeter.setting->in(shown.unit);
}

std::optional<AltimeterSetting> typed_setting() {
	return AltimeterSetting::parse(altimeter_setting.draft, shown.unit);
}

std::optional<AltimeterSetting> field_setting() {
	return altimeter_setting.typed ? typed_setting() : setting_in_use();
}

std::optional<AltimeterSetting> suggested(AltimeterMode mode) {
	if (!shown.pressure_hpa) {
		return std::nullopt;
	}
	return earth::suggested_setting(mode, shown.unit, *shown.pressure_hpa,
									shown.gnss_msl_ft);
}

std::string setting_text(AltimeterSetting setting) {
	char text[16];
	if (setting.unit == PressureUnit::inhg) {
		(void)std::snprintf(text, sizeof text, "%d.%02d", setting.value / 100,
							setting.value % 100);
	} else {
		(void)std::snprintf(text, sizeof text, "%d", setting.value);
	}
	return text;
}

std::string altitude_text(float pressure_hpa, AltimeterSetting setting) {
	const long feet =
		std::lround(earth::indicated_altitude_ft(pressure_hpa, setting) / 10) *
		10;
	char text[16];
	(void)std::snprintf(text, sizeof text, "%s%ld",
						feet < 0 ? TRAFFIC_MINUS : "", std::labs(feet));
	return text;
}

std::string flight_level_text(float pressure_hpa) {
	char text[8];
	(void)std::snprintf(text, sizeof text, "%03d",
						static_cast<int>(earth::flight_level(pressure_hpa)));
	return text;
}

bool altimeter_can_save() {
	return shown.shown_mode == AltimeterMode::std ||
		   field_setting().has_value();
}

void show_altitude_readout() {
	if (!shown.pressure_hpa) {
		lv_subject_set_int(subject_altitude_readout, 0);
		return;
	}
	const float pressure = *shown.pressure_hpa;
	const std::optional<AltimeterSetting> in_use = setting_in_use();
	if (shown.altimeter.mode == AltimeterMode::std || !in_use ||
		!shown.altimeter.setting) {
		publish_text(subject_altitude_readout_value,
					 flight_level_text(pressure).c_str());
		publish_text(subject_altitude_readout_setting, "FL");
		lv_subject_set_int(subject_altitude_readout, 2);
		return;
	}
	AltimeterSetting setting = *shown.altimeter.setting;
	if (lv_subject_get_int(subject_page) == ALTIMETER &&
		shown.shown_mode != AltimeterMode::std && altimeter_setting.typed) {
		setting = typed_setting().value_or(setting);
	}
	publish_text(subject_altitude_readout_value,
				 altitude_text(pressure, setting).c_str());
	publish_text(subject_altitude_readout_setting,
				 (std::string(MODE_NAMES[index(shown.altimeter.mode)]) +
				  setting_text(*in_use))
					 .c_str());
	lv_subject_set_int(subject_altitude_readout, 1);
}

void show_suggestions() {
	for (const AltimeterMode mode : MODES) {
		lv_obj_t* column = find("page_altimeter", SUGGESTIONS[index(mode)]);
		const std::optional<AltimeterSetting> setting = suggested(mode);
		lv_obj_set_hidden(lv_obj_get_child(column, 0), !setting);
		lv_obj_set_clickable(column, setting && shown.shown_mode != AltimeterMode::std);
		if (!setting || !shown.pressure_hpa) {
			continue;
		}
		const float pressure = *shown.pressure_hpa;
		const bool standard = mode == AltimeterMode::std;
		const std::string reading =
			standard ? "FL" + flight_level_text(pressure)
					 : altitude_text(pressure, *setting) + " ft";
		set_text_if_changed(lv_obj_find_by_name(column, "reading"), {reading});
		set_text_if_changed(lv_obj_find_by_name(column, "setting"),
							{standard ? "" : "≈ ", setting_text(*setting)});
	}
}

void show_altimeter_page() {
	Entry& entry = altimeter_setting;
	const bool standard = shown.shown_mode == AltimeterMode::std;
	publish_text(subject_pressure_unit, in_inhg() ? "inHg" : "hPa");
	lv_subject_set_int(subject_altimeter_mode,
					   static_cast<int32_t>(index(shown.shown_mode)));
	entry_field_set_point(entry.field, in_inhg() ? 2 : 0);
	entry.stored[0] = '\0';
	if (const std::optional<AltimeterSetting> stored =
			standard ? AltimeterSetting::standard(shown.unit)
					 : setting_in_use()) {
		(void)std::snprintf(entry.stored, sizeof entry.stored, "%d",
							static_cast<int>(stored->value));
	}
	const bool typed = entry.typed;
	entry.typed = typed && !standard;
	keyboard_set_keys_active(entry.keys, !standard);
	entry_field_set_locked(entry.field, standard);
	show_entry(entry);
	entry.typed = typed;
	show_suggestions();
	show_altitude_readout();
}

void save_altimeter_setting(const char*) {
	Altimeter saved{.mode = shown.shown_mode,
					.setting = shown.altimeter.setting};
	if (saved.mode != AltimeterMode::std) {
		saved.setting = field_setting();
	}
	shown.altimeter = saved;
	actions.set_altimeter(saved);
}

void altimeter_mode_chosen(lv_event_t*) {
	shown.shown_mode = MODES[lv_subject_get_int(subject_altimeter_mode)];
	show_altimeter_page();
}

void suggestion_chosen(lv_event_t* event) {
	const AltimeterMode mode =
		MODES[reinterpret_cast<uintptr_t>(lv_event_get_user_data(event))];
	const std::optional<AltimeterSetting> setting = suggested(mode);
	if (!setting) {
		return;
	}
	Entry& entry = altimeter_setting;
	entry.typed = true;
	(void)std::snprintf(entry.draft, sizeof entry.draft, "%d",
						static_cast<int>(setting->value));
	show_altimeter_page();
}
}

void create_altimeter() {
	shown = {};
	bind_entry(altimeter_setting);
	keyboard_set_save_off_color(altimeter_setting.keys, color_grid);
	keyboard_place_beside(altimeter_setting.keys,
						  find("page_altimeter", "beside"));
	lv_subject_set_int(subject_altimeter_mode,
					   static_cast<int32_t>(index(AltimeterMode::std)));
	for (const char* mode : {"qnh", "qfe", "std"}) {
		on_tap(find("page_altimeter", mode), altimeter_mode_chosen, nullptr);
	}
	for (const AltimeterMode mode : MODES) {
		on_tap(find("page_altimeter", SUGGESTIONS[index(mode)]),
			   suggestion_chosen, reinterpret_cast<void*>(index(mode)));
	}
	on_tap(
		find("page_altimeter", "unit"),
		[](lv_event_t*) {
			actions.set_pressure_unit(in_inhg() ? PressureUnit::hpa
												: PressureUnit::inhg);
		},
		nullptr);
	lv_subject_add_observer(
		subject_page,
		[](lv_observer_t*, lv_subject_t*) { show_altitude_readout(); },
		nullptr);
}

void show_altimeter(const ViewState& model) {
	if (shown.unit != model.settings.pressure_unit) {
		shown.unit = model.settings.pressure_unit;
		altimeter_setting.typed = false;
	}
	shown.altimeter = model.altimeter;
	shown.pressure_hpa = model.pressure_hpa;
	shown.gnss_msl_ft =
		model.gnss.msl_ft ? std::optional(static_cast<float>(*model.gnss.msl_ft))
						  : std::nullopt;
	show_altimeter_page();
}
}

extern "C" void header_middle_clicked(lv_event_t*) {
	using namespace display::screen;
	if (lv_subject_get_int(subject_page) == HOME) {
		altimeter_setting.typed = false;
		shown.shown_mode = shown.altimeter.mode;
		show_altimeter_page();
	}
	header_tapped(ALTIMETER);
}
