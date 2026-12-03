#pragma once

#include <cstdint>
#include <initializer_list>
#include <string_view>

#include "airgrep_ui.h"
#include "display/display.hpp"

namespace display::screen {
extern Actions actions;

lv_obj_t* find(const char* page, const char* name);
void on_tap(lv_obj_t* zone, lv_event_cb_t tapped, void* user_data);
void show_separator(lv_obj_t* row, bool shown);
void show_check(const lv_obj_t* row, bool chosen);
bool publish_text(lv_subject_t* subject, const char* value);
void set_text_if_changed(lv_obj_t* label,
						 std::initializer_list<std::string_view> parts);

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
Page parent(Page page);
void navigate(Page page);
void header_tapped(Page page);
void create_navigation();

struct Entry {
	Page page{};
	const char* page_name{};
	const char* row_name{};
	uint32_t places{};
	uint32_t min_length{};
	bool empty_clears_setting = false;
	bool decimal_without_leading_zero = false;
	void (*save)(const char* draft) = nullptr;
	bool (*can_save)() = nullptr;
	void (*typed_key)() = nullptr;
	lv_obj_t* field = nullptr;
	lv_obj_t* keys = nullptr;
	char stored[9]{};
	char draft[9]{};
	bool typed = false;
};
void bind_entry(Entry& entry);
void show_entry(const Entry& entry);
void create_entries();
void show_entries(const OwnShip& own_ship, uint16_t altitude_filter_ft);
void show_keyboard_language(const char* language);

void create_altimeter();
void show_altimeter(const ViewState& model);

void create_time_zone();
void show_time_zone(const TimeZones& time_zones, const char* language);

void create_system_page();
void show_system_page(const ViewState& model);

void create_status();
void show_status(const ViewState& model);

void create_mode_screens();
void show_mode(const ViewState& model);

void create_traffic();
void show_traffic(const ViewState& model);

void create_theme();
void show_theme(const ViewState& model);
}
