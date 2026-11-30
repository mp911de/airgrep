// Copyright 2026 the original author or authors.
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//      https://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "airgrep_ui.h"
#include "conflicts/conflicts.hpp"
#include "display/pressure_setting.hpp"
#include "display/display.hpp"
#include "earth/atmosphere.hpp"
#include "earth/units.hpp"
#include "greetings.hpp"
#include "system/health.hpp"
#include "variant.hpp"
#include "widgets/entry_field/entry_field.h"
#include "widgets/keyboard/keyboard.h"
#include "widgets/radar/radar.h"
#include "widgets/radar/radar_outline.h"
#include "widgets/traffic_table/traffic_table.h"

namespace display {
namespace {
static_assert(STAGE_WIDTH == WIDTH && STAGE_HEIGHT == HEIGHT);
constexpr uint32_t BLINK_HALF_MS = 1000;
constexpr uint32_t PULSE_MS = 2000;
constexpr int32_t PULSE_STEPS = 12;
constexpr uint32_t IDLE_RETURN_MS = 10000;
constexpr uint32_t IDLE_RETURN_READING_MS = 30000;
constexpr uint8_t SCROLL_LOCK = P16;

enum Page : int32_t {
	HOME,
	SYSTEM,
	WIFI_BATTERY,
	LICENSES,
	LICENSE,
	ICAO_ADDRESS,
	CALLSIGN,
	TIME_ZONE,
	ZONES,
	ALTITUDE,
	ALTIMETER
};
struct PageSettings {
	Page parent;
	uint32_t idle_return_ms;
};

constexpr PageSettings page_settings(Page page) {
	switch (page) {
		case HOME:
		case SYSTEM:
		case WIFI_BATTERY:
			return {HOME, IDLE_RETURN_MS};
		case ALTIMETER:
			return {HOME, IDLE_RETURN_READING_MS};
		case LICENSE:
			return {LICENSES, IDLE_RETURN_READING_MS};
		case ZONES:
			return {TIME_ZONE, IDLE_RETURN_READING_MS};
		case LICENSES:
		case ICAO_ADDRESS:
		case CALLSIGN:
		case TIME_ZONE:
		case ALTITUDE:
			return {SYSTEM, IDLE_RETURN_READING_MS};
	}
	return {HOME, IDLE_RETURN_MS};
}

Actions actions;
lv_obj_t* radar;
lv_obj_t* table;
lv_obj_t* radar_area;
lv_obj_t* traffic_header;
bool home_body_covered;

void page_moved(lv_event_t* event) {
	auto* child = static_cast<lv_obj_t*>(lv_event_get_param(event));
	if (!child || lv_obj_get_parent(child) != home) {
		return;
	}
	const int32_t first_page = lv_obj_get_index(table) + 1;
	if (lv_obj_get_index(child) < first_page) {
		return;
	}
	lv_area_t body;
	lv_obj_get_coords(home, &body);
	body.y1 += TOUCH;
	bool covered = false;
	for (auto i = static_cast<int32_t>(lv_obj_get_child_count(home));
		 i > first_page; --i) {
		auto* page = lv_obj_get_child(home, i - 1);
		lv_obj_set_hidden(page, covered);
		if (!covered) {
			lv_area_t area;
			lv_obj_get_coords(page, &area);
			covered = area.x1 <= body.x1 && area.x2 >= body.x2 &&
					  area.y1 <= body.y1 && area.y2 >= body.y2;
		}
	}
	for (auto* part : {radar_area, traffic_header, table}) {
		lv_obj_set_hidden(part, covered);
	}
	home_body_covered = covered;
}

void home_draw_main(lv_event_t* event) {
	if (home_body_covered && lv_event_get_target_obj(event) == home) {
		lv_event_stop_processing(event);
	}
}
std::optional<Theme> applied_theme;
lv_obj_t* license_rows;
lv_obj_t* transient_mode_screen;
Mode shown_mode = Mode::on;
std::optional<int32_t> charger_fill_percent;
constexpr int32_t CHARGER_FILL_MIN = P8;
std::span<const License> licenses;

void pulse(lv_subject_t* transition, Page page) {
	lv_subject_set_int(transition, page);
	lv_subject_set_int(transition, HOME);
}

void navigate(Page page) {
	const Page front = static_cast<Page>(lv_subject_get_int(subject_page));
	if (front == page) {
		return;
	}
	if (page_settings(page).parent != front) {
		Page open = front;
		for (; open != HOME && open != page;
			 open = page_settings(open).parent) {
			pulse(subject_page_closing, open);
		}
		if (open == page) {
			lv_subject_set_int(subject_page, page);
			return;
		}
	}
	if (page != HOME) {
		lv_subject_set_int(subject_page_closing, HOME);
		if (lv_obj_t* sheet = lv_obj_find_by_name(
				lv_obj_get_child(home, lv_obj_get_index(table) + page),
				"sheet")) {
			lv_obj_scroll_to_y(sheet, 0, LV_ANIM_OFF);
		}
		pulse(subject_page_opening, page);
	}
	lv_subject_set_int(subject_page, page);
}

void on_tap(lv_obj_t* zone, lv_event_cb_t tapped, void* user_data) {
	lv_obj_set_user_flag(zone, TOUCH_ZONE_FLAG, true);
	lv_obj_add_event_cb(zone, tapped, LV_EVENT_CLICKED, user_data);
}

void header_tapped(Page page) {
	navigate(lv_subject_get_int(subject_page) == HOME ? page : HOME);
}

lv_obj_t* find(const char* page, const char* name) {
	return lv_obj_find_by_name(lv_obj_find_by_name(home, page), name);
}

void show_separator(lv_obj_t* row, bool shown) {
	lv_obj_set_hidden(lv_obj_find_by_name(row, "divider"), !shown);
}

void keep_inside(lv_event_t* event) {
	lv_obj_t* sheet = lv_event_get_current_target_obj(event);
	const int32_t y = std::min<int32_t>(lv_obj_get_scroll_top(sheet), 0) -
					  std::min<int32_t>(lv_obj_get_scroll_bottom(sheet), 0);
	if (y != 0) {
		lv_obj_scroll_by(sheet, 0, y, LV_ANIM_OFF);
	}
}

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

constexpr std::string_view UTC = "Etc/UTC";
constexpr int32_t ROW = TOUCH;
constexpr int32_t REVEAL_CONTEXT_ROWS = 2;
struct {
	std::span<const Zone> zones;
	std::string in_use, detected, language;
	std::vector<std::string> regions;
	std::string shown_region;
	bool rows_current{};
} choice;

std::string_view region(std::string_view zone) {
	return zone.substr(0, zone.find('/'));
}

std::string zone_display_name(std::string_view name) {
	std::string text(name);
	std::ranges::replace(text, '_', ' ');
	return text;
}

std::string place(std::string_view zone) {
	if (zone == UTC) {
		return "UTC";
	}
	const size_t slash = zone.rfind('/');
	return zone_display_name(
		slash == std::string_view::npos ? zone : zone.substr(slash + 1));
}

std::string offset(int16_t minutes) {
	char text[16] = "UTC";
	const unsigned away = std::abs(minutes);
	if (away % 60) {
		(void)std::snprintf(text, sizeof text, "UTC%s%u:%02u",
							minutes < 0 ? TRAFFIC_MINUS : "+", away / 60,
							away % 60);
	} else if (away) {
		(void)std::snprintf(text, sizeof text, "UTC%s%u",
							minutes < 0 ? TRAFFIC_MINUS : "+", away / 60);
	}
	return text;
}

void show_check(const lv_obj_t* row, bool chosen) {
	lv_obj_set_style_image_opa(lv_obj_find_by_name(row, "check"),
							   chosen ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
}

void pick(std::string_view zone) {
	actions.set_time_zone(zone == UTC ? "" : std::string(zone).c_str());
	navigate(SYSTEM);
}

lv_obj_t* rows_of(const char* page, const char* list) {
	lv_obj_t* rows = lv_obj_find_by_name(find(page, list), "rows");
	lv_obj_clean(rows);
	return rows;
}

struct {
	std::vector<const Zone*> zones;
	std::vector<lv_obj_t*> rows;
	std::optional<int32_t> first_bound_zone_index;
} listed;

void fill_zones(bool again) {
	const lv_obj_t* sheet = find("page_zones", "sheet");
	const int32_t count = static_cast<int32_t>(listed.zones.size());
	const auto in_view = static_cast<int32_t>(listed.rows.size());
	int32_t first = std::clamp<int32_t>(lv_obj_get_scroll_y(sheet) / ROW, 0,
										std::max<int32_t>(count - in_view, 0));
	if (first == listed.first_bound_zone_index && !again) {
		return;
	}
	listed.first_bound_zone_index = first;
	for (int32_t i = 0; i < in_view; i++) {
		lv_obj_t* row = listed.rows[i];
		const int32_t index = first + i;
		lv_obj_set_hidden(row, index >= count);
		if (index >= count) {
			continue;
		}
		const std::string_view name = listed.zones[index]->iana_name;
		const std::string_view local =
			name.size() > choice.shown_region.size() &&
					name[choice.shown_region.size()] == '/'
				? name.substr(choice.shown_region.size() + 1)
				: name;
		lv_obj_set_y(row, index * ROW);
		lv_label_set_text(lv_obj_find_by_name(row, "label"),
						  zone_display_name(local).c_str());
		lv_label_set_text(lv_obj_find_by_name(row, "note"),
						  offset(listed.zones[index]->offset_min).c_str());
		show_separator(row, index + 1 < count);
		show_check(row, name == choice.in_use);
		lv_obj_set_user_data(row, const_cast<Zone*>(listed.zones[index]));
	}
}

void show_zones(bool scroll_to_selection) {
	lv_obj_t* sheet = find("page_zones", "sheet");
	lv_obj_t* rows =
		lv_obj_find_by_name(find("page_zones", "zone_list"), "rows");
	if (listed.rows.empty()) {
		lv_obj_set_layout(rows, LV_LAYOUT_NONE);
		lv_obj_update_layout(sheet);
		listed.rows.resize(lv_obj_get_height(sheet) / ROW + 2);
		for (lv_obj_t*& row : listed.rows) {
			row = choice_row_create(rows, "", "", true);
			on_tap(
				row,
				[](lv_event_t* event) {
					if (const auto* zone =
							static_cast<const Zone*>(lv_obj_get_user_data(
								lv_event_get_current_target_obj(event)))) {
						pick(zone->iana_name);
					}
				},
				nullptr);
		}
		lv_obj_add_event_cb(
			sheet, [](lv_event_t*) { fill_zones(false); }, LV_EVENT_SCROLL,
			nullptr);
	}
	listed.zones.clear();
	int32_t chosen = 0;
	for (const Zone& zone : choice.zones) {
		if (region(zone.iana_name) == choice.shown_region) {
			if (zone.iana_name == choice.in_use) {
				chosen = static_cast<int32_t>(listed.zones.size());
			}
			listed.zones.push_back(&zone);
		}
	}
	lv_obj_set_height(rows, static_cast<int32_t>(listed.zones.size()) * ROW);
	if (scroll_to_selection) {
		lv_obj_update_layout(sheet);
		lv_obj_scroll_to_y(sheet, 0, LV_ANIM_OFF);
		const int32_t wanted =
			std::max<int32_t>(chosen - REVEAL_CONTEXT_ROWS, 0) * ROW;
		lv_obj_scroll_to_y(sheet,
						   std::min(wanted, lv_obj_get_scroll_bottom(sheet)),
						   LV_ANIM_OFF);
	}
	fill_zones(true);
}

void region_chosen(lv_event_t* event) {
	choice.shown_region = choice.regions[reinterpret_cast<uintptr_t>(
		lv_event_get_user_data(event))];
	lv_label_set_text(find("page_zones", "bar_title"),
					  choice.shown_region.c_str());
	navigate(ZONES);
	show_zones(true);
}

void show_regions() {
	lv_obj_t* quick = rows_of("page_time_zone", "quick_list");
	lv_obj_t* row = choice_row_create(quick, "UTC", "", true);
	show_check(row, choice.in_use == UTC);
	on_tap(row, [](lv_event_t*) { pick(""); }, nullptr);
	const bool found = !choice.detected.empty();
	const bool at_found = found && choice.detected == choice.in_use;
	row =
		choice_row_create(quick, lv_tr("detected"),
						  found ? place(choice.detected).c_str() : "–", false);
	show_check(row, at_found && choice.in_use != UTC);
	lv_obj_set_clickable(row, found);
	on_tap(row, [](lv_event_t*) { pick(choice.detected); }, nullptr);

	lv_obj_t* regions = rows_of("page_time_zone", "region_list");
	for (size_t i = 0; i < choice.regions.size(); i++) {
		const bool holds = !at_found && choice.in_use != UTC &&
						   region(choice.in_use) == choice.regions[i];
		row = license_row_create(regions, choice.regions[i].c_str(),
								 holds ? place(choice.in_use).c_str() : "",
								 i + 1 < choice.regions.size());
		on_tap(row, region_chosen, reinterpret_cast<void*>(i));
	}
}

void draw_choice() {
	if (!choice.rows_current) {
		choice.rows_current = true;
		show_regions();
		if (!choice.shown_region.empty()) {
			show_zones(false);
		}
	}
}

void show_time_zone(const ViewState& model) {
	const std::string_view active =
		*model.zone ? std::string_view(model.zone) : UTC;
	const bool known = choice.zones.data() == model.zones.data() &&
					   choice.zones.size() == model.zones.size();
	if (known && choice.in_use == active &&
		choice.detected == model.zone_detected &&
		choice.language == model.settings.language) {
		return;
	}
	lv_subject_copy_string(subject_zone, place(active).c_str());
	choice.in_use = active;
	choice.detected = model.zone_detected;
	choice.language = model.settings.language;
	if (!known) {
		choice.zones = model.zones;
		choice.regions.clear();
		for (const Zone& zone : model.zones) {
			const std::string_view name = region(zone.iana_name);
			if (name != region(UTC) &&
				(choice.regions.empty() || choice.regions.back() != name)) {
				choice.regions.emplace_back(name);
			}
		}
		listed.zones.clear();
		listed.first_bound_zone_index.reset();
		for (lv_obj_t* row : listed.rows) {
			lv_obj_set_user_data(row, nullptr);
		}
		if (!choice.shown_region.empty() &&
			std::ranges::find(choice.regions, choice.shown_region) ==
				choice.regions.end()) {
			choice.shown_region.clear();
		}
	}
	choice.rows_current = false;
	const auto page = static_cast<Page>(lv_subject_get_int(subject_page));
	if (page == TIME_ZONE || page == ZONES) {
		draw_choice();
	}
}

struct Entry {
	Page page;
	const char* page_name;
	const char* row_name;
	uint32_t places;
	uint32_t min_length;
	bool empty_clears_setting = false;
	bool decimal_without_leading_zero = false;
	void (*save)(const char* draft);
	bool (*can_save)() = nullptr;
	lv_obj_t* field = nullptr;
	lv_obj_t* keys = nullptr;
	char stored[9]{};
	char draft[9]{};
	bool typed = false;
};
void save_icao_address(const char* draft) {
	actions.set_own_ship(draft[0]
							 ? static_cast<uint32_t>(std::strtoul(draft, nullptr, 16))
							 : settings::kNoAddress);
}
void save_callsign(const char* draft) {
	actions.set_own_callsign(draft);
}
void save_altitude_filter(const char* draft) {
	actions.set_altitude_filter(
		static_cast<uint16_t>(std::strtoul(draft, nullptr, 10)));
}
Entry icao_address{.page = ICAO_ADDRESS,
				   .page_name = "page_icao",
				   .row_name = "icao_address",
				   .places = 6,
				   .min_length = 6,
				   .empty_clears_setting = true,
				   .save = save_icao_address};
Entry callsign{.page = CALLSIGN,
			   .page_name = "page_callsign",
			   .row_name = "callsign",
			   .places = 8,
			   .min_length = 1,
			   .empty_clears_setting = true,
			   .save = save_callsign};
constexpr uint32_t decimal_digits(uint32_t number) noexcept {
	return number < 10 ? 1 : 1 + decimal_digits(number / 10);
}
Entry altitude_filter{.page = ALTITUDE,
					  .page_name = "page_altitude",
					  .row_name = "altitude_filter",
					  .places = decimal_digits(ALTITUDE_FILTER_MAX_FT),
					  .min_length = 1,
					  .decimal_without_leading_zero = true,
					  .save = save_altitude_filter};
enum AltimeterMode : int32_t { QNH, QFE, STD };
constexpr auto SETTING_PLACES = static_cast<uint32_t>(
	pressure_setting::get_valid_range(PressureUnit::hpa).most_digits);
constexpr const char* ALTIMETER_MODES[] = {"QNH", "QFE", "STD"};
struct {
	AltimeterMode mode = STD;
	std::optional<int32_t> setting;
	AltimeterMode shown_mode = STD;
	std::optional<float> pressure_hpa;
	std::optional<int32_t> gnss_msl_ft;
	PressureUnit unit = PressureUnit::hpa;
} altimeter;
void save_altimeter_setting(const char* draft);
bool altimeter_can_save();
Entry altimeter_setting{.page = ALTIMETER,
						.page_name = "page_altimeter",
						.row_name = nullptr,
						.places = SETTING_PLACES,
						.min_length = 0,
						.save = save_altimeter_setting,
						.can_save = altimeter_can_save};
Entry* const ENTRIES[] = {&icao_address, &callsign, &altitude_filter,
						  &altimeter_setting};

void show_entry(const Entry& entry) {
	const size_t length = std::strlen(entry.draft);
	entry_field_set(entry.field, entry.places,
					entry.typed ? entry.draft : entry.stored, !entry.typed);
	keyboard_set_save_active(
		entry.keys,
		entry.can_save ? entry.can_save()
					   : entry.typed &&
							 std::strcmp(entry.draft, entry.stored) != 0 &&
							 (length >= entry.min_length ||
							  (length == 0 && entry.empty_clears_setting)));
}

bool update_stored_entry(Entry& entry, const char* value) {
	if (lv_obj_get_child_count(entry.field) != 0 &&
		std::strncmp(entry.stored, value, sizeof(entry.stored) - 1) == 0) {
		return false;
	}
	(void)std::snprintf(entry.stored, sizeof(entry.stored), "%s", value);
	show_entry(entry);
	return true;
}

bool publish_text(lv_subject_t* subject, const char* value) {
	if (std::strcmp(lv_subject_get_string(subject), value) == 0) {
		return false;
	}
	lv_subject_copy_string(subject, value);
	return true;
}

void set_text_if_changed(lv_obj_t* label,
						 std::initializer_list<std::string_view> parts);

bool in_inhg() { return altimeter.unit == PressureUnit::inhg; }

int32_t suggested_setting(float setting_hpa) {
	return static_cast<int32_t>(std::floor(
		in_inhg() ? earth::to_inhg(setting_hpa) * 100 : setting_hpa));
}

float setting_hpa(int32_t setting) {
	return in_inhg() ? earth::to_hpa(static_cast<float>(setting) / 100)
					 : static_cast<float>(setting);
}

std::string setting_text(int32_t setting) {
	char text[16];
	if (in_inhg()) {
		(void)std::snprintf(text, sizeof text, "%d.%02d", setting / 100,
							setting % 100);
	} else {
		(void)std::snprintf(text, sizeof text, "%d", setting);
	}
	return text;
}

std::string altitude_text(float pressure_hpa, float setting) {
	const long feet =
		std::lround(earth::indicated_altitude_m(pressure_hpa, setting) *
					earth::feet_per_metre / 10) *
		10;
	char text[16];
	(void)std::snprintf(text, sizeof text, "%s%ld",
						feet < 0 ? TRAFFIC_MINUS : "", std::labs(feet));
	return text;
}

std::string flight_level(float pressure_hpa) {
	const long level = std::max(
		std::lround(earth::pressure_altitude_m(pressure_hpa) *
					earth::feet_per_metre / 100),
		0L);
	char text[8];
	(void)std::snprintf(text, sizeof text, "%03ld", level);
	return text;
}

std::optional<float> suggested_hpa(AltimeterMode mode) {
	if (!altimeter.pressure_hpa) {
		return std::nullopt;
	}
	switch (mode) {
		case QNH:
			if (!altimeter.gnss_msl_ft) {
				return std::nullopt;
			}
			return earth::altimeter_setting_hpa(
				*altimeter.pressure_hpa,
				static_cast<float>(*altimeter.gnss_msl_ft) /
					earth::feet_per_metre);
		case QFE:
			return altimeter.pressure_hpa;
		case STD:
			break;
	}
	return earth::standard_setting_hpa;
}

std::optional<int32_t> field_setting() {
	const Entry& entry = altimeter_setting;
	return entry.typed ? pressure_setting::parse(entry.draft, altimeter.unit)
					   : altimeter.setting;
}

bool altimeter_can_save() {
	return altimeter.shown_mode == STD || field_setting().has_value();
}

void show_baro() {
	if (!altimeter.pressure_hpa) {
		lv_subject_set_int(subject_baro, 0);
		return;
	}
	const float pressure = *altimeter.pressure_hpa;
	AltimeterMode mode = altimeter.mode;
	std::optional<int32_t> setting = altimeter.setting;
	if (lv_subject_get_int(subject_page) == ALTIMETER &&
		altimeter.shown_mode != STD && altimeter_setting.typed) {
		if (const std::optional<int32_t> typed =
				pressure_setting::parse(altimeter_setting.draft, altimeter.unit)) {
			mode = altimeter.shown_mode;
			setting = typed;
		}
	}
	if (mode != STD && setting) {
		publish_text(subject_baro_value,
					 altitude_text(pressure, setting_hpa(*setting)).c_str());
		publish_text(
			subject_baro_setting,
			(std::string(ALTIMETER_MODES[mode]) + setting_text(*setting))
				.c_str());
		lv_subject_set_int(subject_baro, 1);
	} else {
		publish_text(subject_baro_value, flight_level(pressure).c_str());
		publish_text(subject_baro_setting, "FL");
		lv_subject_set_int(subject_baro, 2);
	}
}

constexpr const char* SUGGESTIONS[] = {"suggest_qnh", "suggest_qfe",
									   "suggest_std"};

void show_suggestions() {
	for (const AltimeterMode mode : {QNH, QFE, STD}) {
		lv_obj_t* column = find("page_altimeter", SUGGESTIONS[mode]);
		const std::optional<float> suggested = suggested_hpa(mode);
		const std::optional<float> pressure = altimeter.pressure_hpa;
		const bool shown = suggested && pressure;
		lv_obj_set_hidden(lv_obj_get_child(column, 0), !shown);
		lv_obj_set_clickable(column, shown);
		if (!shown) {
			continue;
		}
		const int32_t setting = suggested_setting(*suggested);
		const std::string reading =
			mode == STD
				? "FL" + flight_level(*pressure)
				: altitude_text(*pressure, setting_hpa(setting)) + " ft";
		set_text_if_changed(lv_obj_find_by_name(column, "reading"), {reading});
		set_text_if_changed(lv_obj_find_by_name(column, "setting"),
							{(mode == STD ? "" : "≈ ") + setting_text(setting)});
	}
}

void show_altimeter() {
	Entry& entry = altimeter_setting;
	const bool standard = altimeter.shown_mode == STD;
	publish_text(subject_pressure_unit, in_inhg() ? "inHg" : "hPa");
	lv_subject_set_int(subject_altimeter_mode, altimeter.shown_mode);
	entry_field_set_point(entry.field, in_inhg() ? 2 : 0);
	entry.stored[0] = '\0';
	if (standard || altimeter.setting) {
		(void)std::snprintf(
			entry.stored, sizeof entry.stored, "%d",
			standard ? suggested_setting(earth::standard_setting_hpa)
					 : *altimeter.setting);
	}
	const bool typed = entry.typed;
	entry.typed = typed && !standard;
	keyboard_set_keys_active(entry.keys, !standard);
	entry_field_set_locked(entry.field, standard);
	show_entry(entry);
	entry.typed = typed;
	show_suggestions();
	show_baro();
}

void save_altimeter_setting(const char*) {
	altimeter.mode = altimeter.shown_mode;
	if (altimeter.mode != STD) {
		altimeter.setting = field_setting();
	}
}

void altimeter_mode_chosen(lv_event_t*) {
	altimeter.shown_mode =
		static_cast<AltimeterMode>(lv_subject_get_int(subject_altimeter_mode));
	show_altimeter();
}

void suggestion_chosen(lv_event_t* event) {
	const auto mode = static_cast<AltimeterMode>(
		reinterpret_cast<uintptr_t>(lv_event_get_user_data(event)));
	const std::optional<float> suggested = suggested_hpa(mode);
	if (altimeter.shown_mode == STD || !suggested) {
		return;
	}
	Entry& entry = altimeter_setting;
	entry.typed = true;
	(void)std::snprintf(entry.draft, sizeof entry.draft, "%d",
						suggested_setting(*suggested));
	show_altimeter();
}

void show_altimeter_inputs(const ViewState& model) {
	if (altimeter.unit != model.settings.pressure_unit) {
		altimeter.unit = model.settings.pressure_unit;
		altimeter.setting.reset();
		altimeter_setting.typed = false;
	}
	altimeter.pressure_hpa = model.pressure_hpa;
	altimeter.gnss_msl_ft = model.gnss_msl_ft;
	show_altimeter();
}

void open_entry(lv_event_t* event) {
	Entry& entry = *static_cast<Entry*>(lv_event_get_user_data(event));
	entry.typed = false;
	show_entry(entry);
	navigate(entry.page);
}

void key_tapped(lv_obj_t* keys, int key) {
	auto found = std::ranges::find(ENTRIES, keys, &Entry::keys);
	if (found == std::end(ENTRIES)) {
		return;
	}
	Entry& entry = **found;
	if (key == KEYBOARD_KEY_SAVE) {
		entry.save(entry.draft);
		navigate(page_settings(entry.page).parent);
		return;
	}
	if (!entry.typed) {
		entry.typed = true;
		entry.draft[0] = '\0';
	}
	size_t length = std::strlen(entry.draft);
	if (key >= 0 && entry.decimal_without_leading_zero &&
		std::strcmp(entry.draft, "0") == 0) {
		length = 0;
	}
	if (key >= 0 && length < entry.places) {
		entry.draft[length] = static_cast<char>(key);
		entry.draft[length + 1] = '\0';
	} else if (key == KEYBOARD_KEY_DELETE && length > 0) {
		entry.draft[length - 1] = '\0';
	}
	show_entry(entry);
	if (&entry == &altimeter_setting) {
		show_baro();
	}
}

void show_own_ship(const ViewState& model) {
	char address[7]{};
	if (model.own_address != settings::kNoAddress) {
		(void)std::snprintf(
			address, sizeof(address), "%06X",
			static_cast<unsigned>(model.own_address & 0xFFFFFFU));
	}
	update_stored_entry(icao_address, address);
	update_stored_entry(callsign, model.own_callsign);
	publish_text(subject_icao, address[0] ? address : lv_tr("not_set"));
	publish_text(subject_callsign,
				 callsign.stored[0] ? callsign.stored : lv_tr("not_set"));
}

void show_filter(const ViewState& model) {
	char value[sizeof(altitude_filter.stored)];
	(void)std::snprintf(value, sizeof(value), "%u", model.altitude_filter_ft);
	if (update_stored_entry(altitude_filter, value)) {
		lv_subject_snprintf(subject_altitude_filter, "%s ft", value);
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
	{health::kAdsbee, "adsbee", "unresponsive"},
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
	const bool cpu = model.health_bits & health::kCpu;
	if (health_shown.drawn && health_shown.health_bits == model.health_bits &&
		health_shown.language == language &&
		(!cpu || health_shown.cpu_percent == model.busiest_core_percent)) {
		return;
	}
	health_shown.drawn = true;
	health_shown.health_bits = model.health_bits;
	health_shown.cpu_percent = model.busiest_core_percent;
	health_shown.language = language;

	std::vector<const Wording*> found;
	for (const auto& message : health_messages_by_priority) {
		if ((model.health_bits & message.health_bit) &&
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
		if (wording.health_bit == health::kCpu && model.busiest_core_percent) {
			(void)std::snprintf(
				load, sizeof(load), "%u %%",
				static_cast<unsigned>(*model.busiest_core_percent));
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

int32_t gps_symbol(const ViewState& model) {
	if (model.health_bits & (health::kAdsbee | health::kGnss)) {
		return 5;
	}
	if (model.health_bits & health::kAntennaShort) {
		return 3;
	}
	if (model.health_bits & health::kGnssAntennaOpen) {
		return 4;
	}
	return static_cast<int32_t>(model.fix);
}

void show_language(const ViewState& model) {
	const char* language = model.settings.language;
	if (std::strcmp(lv_translation_get_language(), language) != 0) {
		lv_translation_set_language(language);
		keyboard_set_layout(callsign.keys, language);
		show_entry(callsign);
	}
}

std::string_view greeting(const ViewState& model) {
	const greetings::Language* language = &greetings::LANGUAGES[0];
	for (const greetings::Language& candidate : greetings::LANGUAGES) {
		if (std::strcmp(candidate.code, model.settings.language) == 0) {
			language = &candidate;
		}
	}
	std::string_view placeholder = greetings::PLACEHOLDER;
	auto usable = language->greetings |
				  std::views::filter([&](std::string_view candidate) {
					  return model.own_callsign[0] != '\0' ||
							 !candidate.contains(placeholder);
				  });
	const auto count = static_cast<uint32_t>(std::ranges::distance(usable));
	if (count == 0) {
		return {};
	}
	return *std::ranges::next(usable.begin(), static_cast<std::ptrdiff_t>(
												  model.greeting_seed % count));
}

void set_text_if_changed(lv_obj_t* label,
						 std::initializer_list<std::string_view> parts) {
	if (std::ranges::equal(std::string_view(lv_label_get_text(label)),
						   parts | std::views::join)) {
		return;
	}
	std::string text;
	for (const std::string_view part : parts) {
		text.append(part);
	}
	lv_label_set_text(label, text.c_str());
}

struct WelcomeWarmup {
	lv_timer_t* timer{};
	uint32_t started{};
	unsigned bucket{};
	bool simple{};
	bool symbols_done{}, recovery_done{}, recovery_turn{};
};
WelcomeWarmup welcome;
constexpr uint32_t WELCOME_WARMUP_MS = 2000;

void warm_radar(lv_timer_t* timer) {
	auto* panel = static_cast<lv_display_t*>(lv_timer_get_user_data(timer));
	if (lv_tick_elaps(welcome.started) >= WELCOME_WARMUP_MS ||
		(welcome.symbols_done && welcome.recovery_done)) {
		lv_timer_pause(timer);
		return;
	}
	if (!welcome.recovery_done &&
		(welcome.symbols_done || welcome.recovery_turn)) {
		welcome.recovery_done = !radar_warm_recovery_next(radar);
		welcome.recovery_turn = false;
	} else {
		welcome.symbols_done = !radar_symbol_atlas_warm_next(
			panel, welcome.simple, welcome.bucket++);
		welcome.recovery_turn = true;
	}
}

void welcome_event(lv_event_t* event) {
	auto* screen = lv_event_get_current_target_obj(event);
	if (lv_event_get_target_obj(event) != screen) {
		return;
	}
	switch (lv_event_get_code(event)) {
		case LV_EVENT_DRAW_POST:
			if (!welcome.timer) {
				welcome.started = lv_tick_get();
				welcome.timer =
					lv_timer_create(warm_radar, 5, lv_obj_get_display(screen));
			}
			break;
		case LV_EVENT_DELETE:
			if (welcome.timer) {
				lv_timer_delete(welcome.timer);
			}
			welcome = {};
			break;
		default:
			break;
	}
}

void show_unit(const ViewState& model) {
	set_text_if_changed(lv_obj_find_by_name(transient_mode_screen, "unit"),
						{model.device_name, " · ", model.version});
}

void show_startup(const ViewState& model) {
	const bool simple = model.settings.symbol_style == SymbolStyle::simple;
	if (welcome.simple != simple) {
		welcome.simple = simple;
		welcome.bucket = 0;
		welcome.symbols_done = false;
		if (welcome.timer &&
			lv_tick_elaps(welcome.started) < WELCOME_WARMUP_MS) {
			lv_timer_resume(welcome.timer);
		}
	}
	show_unit(model);
	lv_obj_t* label = lv_obj_find_by_name(transient_mode_screen, "greeting");
	const std::string_view text = greeting(model);
	const std::string_view placeholder = greetings::PLACEHOLDER;
	if (const size_t at = text.find(placeholder);
		at != std::string_view::npos) {
		set_text_if_changed(label, {text.substr(0, at), model.own_callsign,
									text.substr(at + placeholder.size())});
	} else {
		set_text_if_changed(label, {text});
	}
}

void show_install(const ViewState& model) {
	show_unit(model);
	set_text_if_changed(lv_obj_find_by_name(transient_mode_screen, "greeting"),
						{lv_tr("installing_firmware")});
}

void show_charger(const ViewState& model) {
	const int32_t charge = lv_subject_get_int(subject_battery);
	if (charger_fill_percent != charge) {
		charger_fill_percent = charge;
		const lv_obj_t* well =
			lv_obj_find_by_name(transient_mode_screen, "well");
		lv_obj_t* fill = lv_obj_find_by_name(well, "fill");
		const lv_obj_t* percent = lv_obj_find_by_name(well, "percent");
		lv_obj_update_layout(well);
		const int32_t charged =
			(lv_obj_get_content_width(well) * charge + 50) / 100;
		lv_obj_set_width(fill, std::max(charged, CHARGER_FILL_MIN));
		lv_obj_set_x(lv_obj_find_by_name(fill, "percent_on"),
					 lv_obj_get_x(percent));
	}

	const lv_obj_t* line = lv_obj_find_by_name(transient_mode_screen, "line");
	lv_obj_t* text = lv_obj_find_by_name(line, "text");
	if (model.battery == charger::BatteryStatus::full) {
		set_text_if_changed(text, {lv_tr("fully_charged")});
	} else if (!model.battery_to_full_min) {
		set_text_if_changed(text, {lv_tr("charging")});
	} else {
		char duration[16];
		(void)std::snprintf(duration, sizeof(duration), "%u:%02u",
							*model.battery_to_full_min / 60u,
							*model.battery_to_full_min % 60u);
		set_text_if_changed(text, {duration});
	}
}

lv_obj_t* create_mode_screen(Mode mode) {
	switch (mode) {
		case Mode::starting:
		case Mode::installing:
			return startup_create();
		case Mode::charger:
			return charger_create();
		case Mode::off: {
			lv_obj_t* black = lv_obj_create(nullptr);
			lv_obj_remove_theme(black, LV_PART_MAIN);
			lv_obj_set_style_bg_color(black, lv_color_black(), LV_PART_MAIN);
			lv_obj_set_style_bg_opa(black, LV_OPA_COVER, LV_PART_MAIN);
			return black;
		}
		case Mode::on:
			break;
	}
	return nullptr;
}

void show_mode(const ViewState& model) {
	if (model.mode != shown_mode) {
		lv_obj_t* left = transient_mode_screen;
		transient_mode_screen = create_mode_screen(model.mode);
		lv_screen_load(transient_mode_screen ? transient_mode_screen : home);
		if (left) {
			lv_obj_delete(left);
		}
		if (model.mode == Mode::starting) {
			lv_obj_add_event_cb(transient_mode_screen, welcome_event,
								LV_EVENT_ALL, nullptr);
		}
		charger_fill_percent.reset();
		shown_mode = model.mode;
	}
	if (model.mode == Mode::starting) {
		show_startup(model);
	} else if (model.mode == Mode::installing) {
		show_install(model);
	} else if (model.mode == Mode::charger) {
		show_charger(model);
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
	if (!model.brightness_adjustable) {
		return 0;
	}
	return model.light_sensor ? 2 : 1;
}

void zoom(int steps) {
	const auto range =
		std::ranges::find(RANGES_NM, lv_subject_get_int(subject_radar_range));
	if (range == std::end(RANGES_NM)) {
		return;
	}
	const auto wanted = range - std::begin(RANGES_NM) + steps;
	if (wanted >= 0 && wanted < std::ssize(RANGES_NM)) {
		actions.set_radar_range(RANGES_NM[wanted]);
	}
}

Theme screen_theme(const ViewState& model) {
	return model.mode == Mode::charger ? Theme::dark : model.settings.theme;
}

void apply_theme(Theme theme) {
	if (applied_theme == theme) {
		return;
	}
	applied_theme = theme;
	const struct {
		lv_subject_t* token;
		lv_color_t light, dark;
	} tokens[] = {
		{color_bg, LIGHT_BG, DARK_BG},
		{color_bg_grouped, LIGHT_BG_GROUPED, DARK_BG_GROUPED},
		{color_surface, LIGHT_SURFACE, DARK_SURFACE},
		{color_separator, LIGHT_SEPARATOR, DARK_SEPARATOR},
		{color_label, LIGHT_LABEL, DARK_LABEL},
		{color_label_2, LIGHT_LABEL_2, DARK_LABEL_2},
		{color_tint, LIGHT_TINT, DARK_TINT},
		{color_green, LIGHT_GREEN, DARK_GREEN},
		{color_on_green, LIGHT_ON_GREEN, DARK_ON_GREEN},
		{color_logo_dot, LIGHT_LOGO_DOT, DARK_LOGO_DOT},
		{color_red, LIGHT_RED, DARK_RED},
		{color_red_dim, LIGHT_RED_DIM, DARK_RED_DIM},
		{color_yellow, LIGHT_YELLOW, DARK_YELLOW},
		{color_grid, LIGHT_GRID, DARK_GRID},
		{color_control, LIGHT_CONTROL, DARK_CONTROL},
		{color_pill, LIGHT_PILL, DARK_PILL},
		{color_pill_label, LIGHT_PILL_LABEL, DARK_PILL_LABEL},
		{color_pill_flarm, LIGHT_PILL_FLARM, DARK_PILL_FLARM},
		{color_pill_flarm_label, LIGHT_PILL_FLARM_LABEL, DARK_PILL_FLARM_LABEL},
	};
	for (const auto& token : tokens) {
		lv_subject_set_color(token.token,
							 theme == Theme::dark ? token.dark : token.light);
	}
}

void return_home(lv_timer_t*) {
	const auto page = static_cast<Page>(lv_subject_get_int(subject_page));
	if (lv_display_get_inactive_time(nullptr) >=
		page_settings(page).idle_return_ms) {
		navigate(HOME);
		traffic_table_scroll_to_top(table);
	}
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

void click_on_tap(lv_event_t* event) {
	for (auto* object = static_cast<lv_obj_t*>(lv_event_get_param(event));
		 object; object = lv_obj_get_parent(object)) {
		if (lv_obj_get_user_flag(object, TOUCH_ZONE_FLAG)) {
			actions.click();
			return;
		}
		if (!lv_obj_is_event_bubble(object)) {
			return;
		}
	}
}

constexpr std::string_view XML_TOUCH_ZONES[] = {
	"touch_left",      "touch_middle",         "touch_right",
	"track",
	"zoom_out",        "zoom_in",              "back_button",
	"light",           "dark",                 "planes",
	"simple",          "brightness_down",      "brightness_up",
	"track_history",   "time_zone_automatic",  "brightness_automatic",
	"conflict_indicator"};

lv_obj_tree_walk_res_t mark_touch_zone(lv_obj_t* object, void*) {
	const char* name = lv_obj_get_name(object);
	if (name && std::ranges::contains(XML_TOUCH_ZONES, std::string_view(name))) {
		lv_obj_set_user_flag(object, TOUCH_ZONE_FLAG, true);
	}
	return LV_OBJ_TREE_WALK_NEXT;
}

const void* symbol(traffic::TargetKind kind) {
	switch (kind) {
		case traffic::TargetKind::light:
			return symbol_light;
		case traffic::TargetKind::airliner:
			return symbol_airliner;
		case traffic::TargetKind::glider:
			return symbol_glider;
		case traffic::TargetKind::helicopter:
			return symbol_helicopter;
		case traffic::TargetKind::balloon:
			return symbol_balloon;
		case traffic::TargetKind::unknown:
			break;
	}
	return symbol_unknown;
}

traffic_source_t row_source(traffic::Source source) {
	switch (source) {
		case traffic::Source::adsb:
		case traffic::Source::adsb_other:
			return TRAFFIC_ADSB;
		case traffic::Source::adsr:
			return TRAFFIC_ADSR;
		case traffic::Source::tisb:
			return TRAFFIC_TISB;
		case traffic::Source::flarm:
			return TRAFFIC_FLARM;
		case traffic::Source::other:
			break;
	}
	return TRAFFIC_UNKNOWN_SOURCE;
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
	const char* network = model.wifi_network ? model.wifi_network : "";
	const char* password = model.wifi_password ? model.wifi_password : "";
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
	const bool present = model.battery != charger::BatteryStatus::absent;
	lv_subject_set_int(subject_battery_state,
					   static_cast<int32_t>(model.battery));
	lv_subject_set_int(subject_battery, present ? model.battery_percent : 0);
	lv_subject_set_int(subject_battery_fill,
					   present ? (P32 * model.battery_percent + 50) / 100 : 0);
	if (present && model.battery_remaining_min) {
		lv_subject_snprintf(subject_battery_remaining, "%u:%02u h",
							*model.battery_remaining_min / 60u,
							*model.battery_remaining_min % 60u);
	} else {
		lv_subject_copy_string(subject_battery_remaining, "–");
	}
}

constexpr uint32_t encode_row_id(traffic::TargetId target) {
	return static_cast<uint32_t>(target.source) << 24U | target.address;
}

constexpr traffic::TargetId decode_row_id(uint32_t id) {
	return {id & 0xFFFFFFU, static_cast<traffic::Source>(id >> 24U)};
}

void target_action(traffic_action_t action, uint32_t id) {
	const traffic::TargetId target = decode_row_id(id);
	if (action == TRAFFIC_ACTION_OWN_SHIP) {
		actions.set_own_ship(target.address);
	} else {
		actions.set_muted(target, action == TRAFFIC_ACTION_MUTE);
	}
}

conflicts::Level attention(const Target& target) {
	return target.muted ? conflicts::Level::other : target.level;
}

constexpr size_t MAX_BEYOND_ROWS = 10;

radar_target_t to_radar(const Target& target, bool tracks) {
	radar_target_t out{};
	out.symbol = symbol(target.kind);
	out.level = static_cast<conflict_level_t>(target.level);
	out.muted = target.muted;
	out.track_valid = target.track_valid;
	out.bearing_deg = static_cast<int16_t>(target.bearing_deg);
	out.track_deg = static_cast<int16_t>(target.track_deg);
	out.relative_altitude_hundreds_ft = target.relative_altitude_hundreds_ft.value_or(0);
	out.relative_altitude_unknown = !target.relative_altitude_hundreds_ft;
	out.vertical_trend = static_cast<int8_t>(target.vertical_trend);
	out.distance_nm = target.distance_nm;
	const bool show_track = tracks && !target.muted;
	out.predicted = show_track && target.predicted;
	out.speed_kt = out.predicted ? target.speed_kt : 0;
	out.turn_dps = out.predicted ? target.turn_dps : 0;
	out.tail_count =
		show_track ? std::min<size_t>(target.tail_count, kTailSamples) : 0;
	std::copy_n(target.tail, out.tail_count, out.tail);
	return out;
}

void show_radar(std::span<const Target> inside, std::span<const Target> beyond,
				bool tracks) {
	std::array<int16_t, RADAR_MAX_TARGETS> bearings{};
	std::array<conflict_level_t, RADAR_MAX_TARGETS> levels{};
	inside = inside.first(std::min<size_t>(inside.size(), RADAR_MAX_TARGETS));
	for (size_t i = 0; i < inside.size(); i++) {
		const radar_target_t target = to_radar(inside[i], tracks);
		radar_set_target(radar, static_cast<uint32_t>(i), &target);
	}
	radar_set_target_count(radar, static_cast<uint32_t>(inside.size()));
	size_t marked = 0;
	for (const Target& target : beyond) {
		if (target.show_beyond_ring_marker && marked < bearings.size()) {
			levels[marked] = static_cast<conflict_level_t>(attention(target));
			bearings[marked++] = static_cast<int16_t>(target.bearing_deg);
		}
	}
	radar_set_beyond(radar, bearings.data(), levels.data(),
					 static_cast<uint32_t>(marked));
}

radar_band_level_t radar_region(conflicts::BandRegion region) {
	switch (region) {
		case conflicts::BandRegion::preventive:
			return RADAR_BAND_PREVENTIVE;
		case conflicts::BandRegion::corrective:
			return RADAR_BAND_CORRECTIVE;
		case conflicts::BandRegion::warning:
			return RADAR_BAND_WARNING;
		case conflicts::BandRegion::recovery:
			return RADAR_BAND_RECOVERY;
	}
	return RADAR_BAND_NONE;
}

void show_tape(radar_tape_t tape, std::span<const conflicts::Band> source,
			   float units_per_half_tape) {
	std::array<radar_tape_band_t, RADAR_MAX_BANDS> bands{};
	size_t count = 0;
	for (const conflicts::Band& band :
		 source.first(std::min(source.size(), bands.size()))) {
		bands[count++] = {band.from / units_per_half_tape,
						  band.to / units_per_half_tape,
						  radar_region(band.region)};
	}
	radar_set_tape(radar, tape, bands.data(), static_cast<uint32_t>(count));
}

void show_bands(const ViewState& model) {
	std::array<radar_track_band_t, RADAR_MAX_BANDS> bands{};
	size_t count = 0;
	for (const conflicts::Band& band : model.track_bands.first(
			 std::min(model.track_bands.size(), bands.size()))) {
		bands[count++] = {band.from, band.to, radar_region(band.region)};
	}
	radar_set_track_bands(radar, bands.data(), static_cast<uint32_t>(count));
	show_tape(RADAR_TAPE_ALTITUDE, model.altitude_bands,
			  conflicts::kAltitudeBandSpanFt);
	show_tape(RADAR_TAPE_SPEED, model.speed_bands, conflicts::kSpeedBandSpanKt);
}

conflicts::Level table_highest_level = conflicts::Level::other;

void show_table(std::span<const Target> targets, size_t inside,
				const ViewState& model) {
	conflicts::Level highest = conflicts::Level::other;
	for (const Target& target : targets) {
		highest = std::max(highest, attention(target));
	}
	const bool scroll_on_escalation =
		highest > table_highest_level && highest >= conflicts::Level::advisory;
	if (scroll_on_escalation) {
		traffic_table_scroll_to_top(table);
	}
	table_highest_level = highest;

	targets =
		targets.first(std::min<size_t>(targets.size(), TRAFFIC_TABLE_MAX_ROWS));
	traffic_table_begin_rows(table, static_cast<uint32_t>(targets.size()),
							 static_cast<uint32_t>(inside));
	for (size_t i = 0; i < targets.size(); i++) {
		const Target& target = targets[i];
		char address[7]{};
		if (!target.callsign[0]) {
			(void)std::snprintf(address, sizeof(address), "%06X",
								static_cast<unsigned>(target.address));
		}
		const traffic_row_t row{
			.target_id = encode_row_id({target.address, target.source}),
			.title = target.callsign[0] ? target.callsign : address,
			.source = row_source(target.source),
			.level = static_cast<conflict_level_t>(target.level),
			.muted = target.muted,
			.own_ship_offered = target.own_ship_candidate,
			.relative_position_available =
				target.radar_position != RadarPosition::unknown,
			.relative_altitude_hundreds_ft = target.relative_altitude_hundreds_ft.value_or(0),
			.relative_altitude_unknown = !target.relative_altitude_hundreds_ft,
			.vertical_trend = static_cast<int8_t>(target.vertical_trend),
			.relative_bearing_deg = static_cast<int16_t>(target.bearing_deg),
			.distance_nm = target.distance_nm,
			.conflict_in_s = target.conflict_in_s.value_or(TRAFFIC_NO_CONFLICT),
		};
		traffic_table_set_row(table, static_cast<uint32_t>(i), &row);
	}
	char band[TRAFFIC_TABLE_BAND_SIZE];
	(void)std::snprintf(band, sizeof(band), "%s %u NM", lv_tr("beyond"),
						model.settings.radar_range_nm);
	traffic_table_set_band(table, band);
}

void show_traffic(const ViewState& model) {
	const bool fix = model.fix != adsbee::Fix::none;
	const size_t inside =
		fix ? std::min(model.traffic_inside, model.traffic.size())
			: model.traffic.size();
	if (fix) {
		show_radar(model.traffic.first(inside), model.traffic.subspan(inside),
				   model.settings.track_history);
	} else {
		show_radar({}, {}, model.settings.track_history);
	}
	const size_t rows =
		std::min(inside + MAX_BEYOND_ROWS, model.traffic.size());
	show_table(model.traffic.first(rows), inside, model);
	show_bands(model);
}
}

void create(lv_display_t*, const Actions& handlers) {
	actions = handlers;
	applied_theme.reset();
	licenses = {};
	choice = {};
	listed = {};
	welcome = {};
	shown_mode = Mode::on;
	transient_mode_screen = nullptr;
	charger_fill_percent.reset();
	health_shown = {};
	table_highest_level = conflicts::Level::other;
	for (Entry* entry : ENTRIES) {
		entry->stored[0] = '\0';
		entry->draft[0] = '\0';
		entry->typed = false;
	}
	altimeter = {};
	airgrep_ui_init(nullptr);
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
	on_tap(
		find("page_system", "time_zone"),
		[](lv_event_t*) {
			draw_choice();
			navigate(TIME_ZONE);
		},
		nullptr);
	radar = lv_obj_find_by_name(home, "radar");
	table = lv_obj_find_by_name(home, "traffic");
	license_rows =
		lv_obj_find_by_name(find("page_licenses", "license_list"), "rows");
	radar_area = lv_obj_get_parent(radar);
	traffic_header = lv_obj_find_by_name(home, "traffic_header");
	home_body_covered = false;
	lv_obj_add_event_cb(home, page_moved, LV_EVENT_CHILD_CHANGED, nullptr);
	lv_obj_add_event_cb(
		home, home_draw_main,
		static_cast<lv_event_code_t>(LV_EVENT_DRAW_MAIN | LV_EVENT_PREPROCESS),
		nullptr);
	traffic_table_set_action_cb(table, target_action);
	lv_obj_t* to_licenses = find("page_system", "licenses");
	lv_obj_set_clickable(to_licenses, true);
	on_tap(to_licenses, [](lv_event_t*) { navigate(LICENSES); }, nullptr);
	for (Entry* entry : ENTRIES) {
		entry->field = find(entry->page_name, "field");
		entry->keys = find(entry->page_name, "keys");
		keyboard_set_cb(entry->keys, key_tapped);
		if (!entry->row_name) {
			continue;
		}
		lv_obj_t* to_entry = find("page_system", entry->row_name);
		lv_obj_set_clickable(to_entry, true);
		on_tap(to_entry, open_entry, entry);
	}
	keyboard_set_save_off_color(altimeter_setting.keys, color_grid);
	keyboard_place_beside(altimeter_setting.keys,
						  find("page_altimeter", "beside"));
	lv_subject_set_int(subject_altimeter_mode, STD);
	for (const char* mode : {"qnh", "qfe", "std"}) {
		on_tap(find("page_altimeter", mode), altimeter_mode_chosen, nullptr);
	}
	for (const AltimeterMode mode : {QNH, QFE, STD}) {
		on_tap(find("page_altimeter", SUGGESTIONS[mode]), suggestion_chosen,
			   reinterpret_cast<void*>(static_cast<uintptr_t>(mode)));
	}
	on_tap(
		find("page_altimeter", "unit"),
		[](lv_event_t*) {
			actions.set_pressure_unit(in_inhg() ? PressureUnit::hpa
												: PressureUnit::inhg);
		},
		nullptr);
	lv_subject_add_observer(
		subject_page, [](lv_observer_t*, lv_subject_t*) { show_baro(); },
		nullptr);
	for (const char* page : {"page_system", "page_licenses", "page_license",
							 "page_time_zone", "page_zones"}) {
		lv_obj_add_event_cb(find(page, "sheet"), keep_inside, LV_EVENT_SCROLL,
							nullptr);
	}
	for (lv_indev_t* input = lv_indev_get_next(nullptr); input;
		 input = lv_indev_get_next(input)) {
		lv_indev_set_scroll_limit(input, SCROLL_LOCK);
		lv_indev_add_event_cb(input, click_on_tap, LV_EVENT_CLICKED, nullptr);
	}
	lv_obj_tree_walk(home, mark_touch_zone, nullptr);
	lv_subject_add_observer_obj(subject_gps_symbol, pulse_while_searching,
								lv_obj_find_by_name(home, "gps_search"),
								nullptr);
	lv_timer_create(blink, BLINK_HALF_MS, nullptr);
	lv_timer_create(return_home, 1000, nullptr);
	lv_screen_load(home);
}

void update(const ViewState& model) {
	const UiSettings& settings = model.settings;
	const Theme theme = screen_theme(model);
	apply_theme(theme);
	lv_subject_set_int(subject_theme_dark, theme == Theme::dark);
	lv_subject_set_int(subject_track_history, settings.track_history);
	lv_subject_set_int(subject_symbol_style,
					   std::to_underlying(settings.symbol_style));
	lv_subject_set_int(subject_conflict_indicator, settings.conflict_indicator);
	lv_subject_set_int(subject_time_zone_automatic, model.time_zone_automatic);
	lv_subject_set_int(subject_brightness_rows, brightness_rows(model));
	lv_subject_set_int(subject_brightness_automatic,
					   settings.brightness_mode_in_use(model.light_sensor) ==
						   BrightnessMode::automatic);
	lv_subject_set_int(subject_brightness_step,
					   settings.brightness_step_in_use(model.light_sensor));
	lv_subject_set_int(subject_radar_range, settings.radar_range_nm);
	lv_subject_set_int(subject_antenna, static_cast<int32_t>(model.antenna));
	lv_subject_set_int(subject_health,
					   std::to_underlying(health::severity(model.health_bits)));
	const int32_t symbol = gps_symbol(model);
	lv_subject_set_int(subject_gps, static_cast<int32_t>(model.fix));
	lv_subject_set_int(subject_gps_symbol, symbol);
	lv_subject_set_int(subject_satellites, model.satellites);
	lv_subject_set_int(
		subject_signal,
		symbol == 5 ? -1 : std::to_underlying(model.gnss_signal_quality));
	lv_subject_snprintf(subject_time, "%02u:%02u", model.hour, model.minute);
	lv_subject_copy_string(subject_time_zone, model.zone_abbreviation);
	lv_subject_copy_string(subject_device_id, model.device_id);
	lv_subject_set_int(subject_alert, model.alert);
	lv_subject_set_int(subject_wifi, model.wifi_on);
	lv_subject_set_int(subject_muted, model.muted);
	lv_subject_copy_string(subject_version, model.version);
	show_language(model);
	show_health(model);
	show_battery(model);
	show_mode(model);
	show_wifi(model);
	show_own_ship(model);
	show_filter(model);
	show_altimeter_inputs(model);
	show_licenses(model);
	show_time_zone(model);
	show_traffic(model);
}
}

extern "C" {
void header_left_clicked(lv_event_t*) {
	display::header_tapped(display::SYSTEM);
}
void header_middle_clicked(lv_event_t*) {
	if (lv_subject_get_int(subject_page) == display::HOME) {
		display::altimeter_setting.typed = false;
		display::altimeter.shown_mode = display::altimeter.mode;
		display::show_altimeter();
	}
	display::header_tapped(display::ALTIMETER);
}
void header_right_clicked(lv_event_t*) {
	display::header_tapped(display::WIFI_BATTERY);
}
void zoom_out_clicked(lv_event_t*) { display::zoom(1); }
void zoom_in_clicked(lv_event_t*) { display::zoom(-1); }
}
