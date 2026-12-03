#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "screen.hpp"
#include "widgets/traffic_types.h"

namespace display::screen {
namespace {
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

struct {
	std::vector<const Zone*> zones;
	std::vector<lv_obj_t*> rows;
	std::optional<int32_t> first_bound_zone_index;
} listed;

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

void pick(std::string_view zone) {
	actions.set_time_zone(zone == UTC ? "" : std::string(zone).c_str());
	navigate(SYSTEM);
}

lv_obj_t* rows_of(const char* page, const char* list) {
	lv_obj_t* rows = lv_obj_find_by_name(find(page, list), "rows");
	lv_obj_clean(rows);
	return rows;
}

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
	row = choice_row_create(quick, lv_tr("detected"),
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
}

void create_time_zone() {
	choice = {};
	listed = {};
	on_tap(
		find("page_system", "time_zone"),
		[](lv_event_t*) {
			draw_choice();
			navigate(TIME_ZONE);
		},
		nullptr);
}

void show_time_zone(const TimeZones& time_zones, const char* language) {
	const std::string_view active =
		*time_zones.in_use ? std::string_view(time_zones.in_use) : UTC;
	const bool known = choice.zones.data() == time_zones.zones.data() &&
					   choice.zones.size() == time_zones.zones.size();
	if (known && choice.in_use == active &&
		choice.detected == time_zones.detected &&
		choice.language == language) {
		return;
	}
	lv_subject_copy_string(subject_zone, place(active).c_str());
	choice.in_use = active;
	choice.detected = time_zones.detected;
	choice.language = language;
	if (!known) {
		choice.zones = time_zones.zones;
		choice.regions.clear();
		for (const Zone& zone : time_zones.zones) {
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
}
