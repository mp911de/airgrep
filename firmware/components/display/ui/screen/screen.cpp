#include "screen.hpp"

#include <cstring>
#include <ranges>
#include <string>

#include "variant.hpp"

namespace display {
namespace screen {
Actions actions;

lv_obj_t* find(const char* page, const char* name) {
	return lv_obj_find_by_name(lv_obj_find_by_name(home, page), name);
}

void on_tap(lv_obj_t* zone, lv_event_cb_t tapped, void* user_data) {
	lv_obj_set_user_flag(zone, TOUCH_ZONE_FLAG, true);
	lv_obj_add_event_cb(zone, tapped, LV_EVENT_CLICKED, user_data);
}

void show_separator(lv_obj_t* row, bool shown) {
	lv_obj_set_hidden(lv_obj_find_by_name(row, "divider"), !shown);
}

void show_check(const lv_obj_t* row, bool chosen) {
	lv_obj_set_style_image_opa(lv_obj_find_by_name(row, "check"),
							   chosen ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
}

bool publish_text(lv_subject_t* subject, const char* value) {
	if (std::strcmp(lv_subject_get_string(subject), value) == 0) {
		return false;
	}
	lv_subject_copy_string(subject, value);
	return true;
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

namespace {
static_assert(STAGE_WIDTH == WIDTH && STAGE_HEIGHT == HEIGHT);
constexpr uint8_t SCROLL_LOCK = P16;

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

void show_language(const ViewState& model) {
	const char* language = model.settings.language;
	if (std::strcmp(lv_translation_get_language(), language) != 0) {
		lv_translation_set_language(language);
		show_keyboard_language(language);
	}
}
}
}

void create(lv_display_t*, const Actions& handlers) {
	using namespace screen;
	actions = handlers;
	create_theme();
	create_mode_screens();
	airgrep_ui_init(nullptr);
	create_navigation();
	create_system_page();
	create_time_zone();
	create_entries();
	create_altimeter();
	create_traffic();
	create_status();
	for (lv_indev_t* input = lv_indev_get_next(nullptr); input;
		 input = lv_indev_get_next(input)) {
		lv_indev_set_scroll_limit(input, SCROLL_LOCK);
		lv_indev_add_event_cb(input, click_on_tap, LV_EVENT_CLICKED, nullptr);
	}
	lv_obj_tree_walk(home, mark_touch_zone, nullptr);
	lv_screen_load(home);
}

void update(const ViewState& model) {
	using namespace screen;
	show_theme(model);
	show_status(model);
	show_language(model);
	show_system_page(model);
	show_mode(model);
	show_entries(model.own_ship, model.altitude_filter_ft);
	show_altimeter(model);
	show_time_zone(model.time_zones, model.settings.language);
	show_traffic(model);
}
}
