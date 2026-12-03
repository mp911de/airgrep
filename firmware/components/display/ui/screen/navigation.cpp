#include <algorithm>

#include "screen.hpp"
#include "widgets/traffic_table/traffic_table.h"

namespace display::screen {
namespace {
constexpr uint32_t IDLE_RETURN_MS = 10000;
constexpr uint32_t IDLE_RETURN_READING_MS = 30000;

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

void pulse(lv_subject_t* transition, Page page) {
	lv_subject_set_int(transition, page);
	lv_subject_set_int(transition, HOME);
}

void keep_inside(lv_event_t* event) {
	lv_obj_t* sheet = lv_event_get_current_target_obj(event);
	const int32_t y = std::min<int32_t>(lv_obj_get_scroll_top(sheet), 0) -
					  std::min<int32_t>(lv_obj_get_scroll_bottom(sheet), 0);
	if (y != 0) {
		lv_obj_scroll_by(sheet, 0, y, LV_ANIM_OFF);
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
}

Page parent(Page page) { return page_settings(page).parent; }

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

void header_tapped(Page page) {
	navigate(lv_subject_get_int(subject_page) == HOME ? page : HOME);
}

void create_navigation() {
	table = lv_obj_find_by_name(home, "traffic");
	radar_area = lv_obj_get_parent(lv_obj_find_by_name(home, "radar"));
	traffic_header = lv_obj_find_by_name(home, "traffic_header");
	home_body_covered = false;
	lv_obj_add_event_cb(home, page_moved, LV_EVENT_CHILD_CHANGED, nullptr);
	lv_obj_add_event_cb(
		home, home_draw_main,
		static_cast<lv_event_code_t>(LV_EVENT_DRAW_MAIN | LV_EVENT_PREPROCESS),
		nullptr);
	for (const char* page : {"page_system", "page_licenses", "page_license",
							 "page_time_zone", "page_zones"}) {
		lv_obj_add_event_cb(find(page, "sheet"), keep_inside, LV_EVENT_SCROLL,
							nullptr);
	}
	lv_timer_create(return_home, 1000, nullptr);
}
}

extern "C" {
void header_left_clicked(lv_event_t*) {
	display::screen::header_tapped(display::screen::SYSTEM);
}
void header_right_clicked(lv_event_t*) {
	display::screen::header_tapped(display::screen::WIFI_BATTERY);
}
}
