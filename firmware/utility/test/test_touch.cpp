#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "airgrep_ui.h"
#include "app/connection.hpp"
#include "check.hpp"
#include "device/fixtures.hpp"
#include "display/display.hpp"
#include "gestures.hpp"
#include "lvgl.h"
#include "src/lvgl_private.h"

// No object takes a touch from the target it lies in. A target is an object
// that answers a finger. LVGL hands a touch to the innermost clickable object
// under it, and an object that neither answers nor passes the touch on to the
// target around it leaves a place on the target where a tap does nothing.

namespace {
using namespace std::chrono_literals;
using gestures::Touch;

constexpr uint32_t kStepMs = 10, kSettleMs = 2500;

// Where a finger goes: the object the names lead to from the screen inward,
// or the child of it that takes a finger and lies nearest to a corner.
struct Finger {
	std::vector<const char*> names;
	enum Child : uint8_t {
		itself,
		upper_left,
		lower_left,
		lower_right
	} child = itself;
	enum Move : uint8_t {
		tap,
		swipe_left,
		swipe_right,
		drag_to_end
	} move = tap;
};

// What the fingers of a page have to leave on the display and on the device.
// open: the page that lies on the stage, none on Home. A text: a label of
// that text inside the object of that name on the open page. at_end: the
// sheet of the open page rests on its end. stored: what the device stores as
// the settings of the display.
struct Page {
	const char* name;
	std::vector<Finger> fingers;
	const char* open = nullptr;
	const char* inside = nullptr;
	const char* text = nullptr;
	bool at_end = false;
	bool (*stored)(const display::UiSettings&) = nullptr;
};

constexpr const char* kPages[] = {
	"page_system",    "page_wifi",  "page_licenses",
	"page_license",   "page_icao",  "page_callsign",
	"page_time_zone", "page_zones", "page_altitude"};

// The pages of the variant and the way to each from Home. Together the ways
// touch a target at each corner of the stage and a row of a list.
std::vector<Page> pages() {
	const Finger left{{"header", "touch_left"}};
	const Finger first_row{{"traffic"}, Finger::upper_left};
	const Finger sheet{{"page_system", "sheet"}};
	const Finger callsign_row{{"page_system", "callsign"}};
	const Finger time_zone_row{{"page_system", "time_zone"}};
	const Finger licenses_row{{"page_system", "licenses"}};
	const Finger keys{{"page_callsign", "keys"}};
	const auto to_end = [](Finger finger) {
		finger.move = Finger::drag_to_end;
		return finger;
	};
	const auto swiped = [](Finger finger, Finger::Move move) {
		finger.move = move;
		return finger;
	};
	const auto child = [](Finger finger, Finger::Child child) {
		finger.child = child;
		return finger;
	};
	const Finger key_lower_left = child(keys, Finger::lower_left);
	const Finger save_lower_right = child(keys, Finger::lower_right);
	return {
		{"home", {}},
		{"home, row swiped left", {swiped(first_row, Finger::swipe_left)}},
		{"home, row swiped right", {swiped(first_row, Finger::swipe_right)}},
		{"wifi and battery, upper right",
		 {{{"header", "touch_right"}}},
		 "page_wifi"},
		{"system, upper left", {left}, "page_system"},
		{"altitude",
		 {left, {{"page_system", "altitude_filter"}}},
		 "page_altitude"},
		{"callsign", {left, callsign_row}, "page_callsign"},
		{"callsign, the key at the lower left",
		 {left, callsign_row, key_lower_left},
		 "page_callsign",
		 "field",
		 "Z"},
		{"callsign, Save at the lower right",
		 {left, callsign_row, key_lower_left, save_lower_right},
		 "page_system",
		 "callsign",
		 "Z"},
		{"icao address",
		 {left, {{"page_system", "icao_address"}}},
		 "page_icao"},
		{"time zone", {left, time_zone_row}, "page_time_zone"},
		{"time zone, region",
		 {left,
		  time_zone_row,
		  {{"page_time_zone", "region_list", "rows"}, Finger::upper_left}},
		 "page_zones"},
		{"system, at its end",
		 {left, to_end(sheet)},
		 "page_system",
		 nullptr,
		 nullptr,
		 true},
		{"licenses", {left, to_end(sheet), licenses_row}, "page_licenses"},
		{"license, a row of the list",
		 {left,
		  to_end(sheet),
		  licenses_row,
		  {{"page_licenses", "license_list", "rows"}, Finger::upper_left}},
		 "page_license"},
		{"theme Dark, then symbols Simple",
		 {left,
		  {{"page_system", "dark"}},
		  to_end(sheet),
		  {{"page_system", "simple"}}},
		 "page_system",
		 nullptr,
		 nullptr,
		 true,
		 [](const display::UiSettings& stored) {
			 return stored.symbol_style == display::SymbolStyle::simple &&
					stored.theme == display::Theme::dark;
		 }},
	};
}

bool answers(lv_obj_t* object) {
	constexpr lv_event_code_t touched[] = {
		LV_EVENT_ALL,           LV_EVENT_PRESSED,        LV_EVENT_PRESSING,
		LV_EVENT_SHORT_CLICKED, LV_EVENT_SINGLE_CLICKED, LV_EVENT_CLICKED,
		LV_EVENT_LONG_PRESSED,  LV_EVENT_RELEASED,       LV_EVENT_GESTURE,
		LV_EVENT_VALUE_CHANGED};
	for (uint32_t i = 0; i < lv_obj_get_event_count(object); i++) {
		const lv_event_dsc_t* handler = lv_obj_get_event_dsc(object, i);
		const auto code = static_cast<lv_event_code_t>(
			handler->filter & ~static_cast<uint32_t>(LV_EVENT_PREPROCESS));
		if (std::ranges::find(touched, code) != std::end(touched)) {
			return true;
		}
	}
	// A control of LVGL takes its touches in its class: a switch, a keyboard.
	for (const lv_obj_class_t* kind = lv_obj_get_class(object);
		 kind && kind != &lv_obj_class; kind = kind->base_class) {
		if (kind->group_def == LV_OBJ_CLASS_GROUP_DEF_TRUE) {
			return true;
		}
	}
	return false;
}

bool shown(lv_obj_t* object) {
	lv_area_t area;
	lv_obj_get_coords(object, &area);
	const lv_area_t panel{
		0, 0,
		lv_display_get_horizontal_resolution(lv_display_get_default()) - 1,
		lv_display_get_vertical_resolution(lv_display_get_default()) - 1};
	return lv_obj_is_visible(object) && lv_area_intersect(&area, &area, &panel);
}

lv_obj_t* object_of(const Finger& finger) {
	lv_obj_t* object = lv_screen_active();
	for (const char* name : finger.names) {
		object = object ? lv_obj_find_by_name(object, name) : nullptr;
	}
	if (!object || finger.child == Finger::itself) {
		return object;
	}
	lv_obj_t* nearest = nullptr;
	lv_area_t nearest_area{};
	for (uint32_t i = 0; i < lv_obj_get_child_count(object); i++) {
		lv_obj_t* child = lv_obj_get_child(object, static_cast<int32_t>(i));
		if (!shown(child) || !lv_obj_is_clickable(child)) {
			continue;
		}
		lv_area_t area;
		lv_obj_get_coords(child, &area);
		const bool lower = area.y1 > nearest_area.y1,
				   level = area.y1 == nearest_area.y1;
		const bool nearer = finger.child == Finger::upper_left
								? area.y1 < nearest_area.y1 ||
									  (level && area.x1 < nearest_area.x1)
							: finger.child == Finger::lower_left
								? lower || (level && area.x1 < nearest_area.x1)
								: lower || (level && area.x2 > nearest_area.x2);
		if (!nearest || nearer) {
			nearest = child;
			nearest_area = area;
		}
	}
	return nearest;
}

Touch touch_of(Finger::Move move, lv_obj_t* object) {
	lv_area_t area;
	lv_obj_get_coords(object, &area);
	const int32_t width = lv_area_get_width(&area),
				  height = lv_area_get_height(&area);
	const int32_t center_x = area.x1 + width / 2,
				  center_y = area.y1 + height / 2;
	const int32_t left = area.x1 + width / 4, right = area.x2 - width / 4;
	switch (move) {
		case Finger::tap:
			break;
		case Finger::swipe_left:
			return {Touch::drag, right, center_y, left, center_y};
		case Finger::swipe_right:
			return {Touch::drag, left, center_y, right, center_y};
		case Finger::drag_to_end:
			return {Touch::drag, left, area.y2 - height / 8, left,
					area.y1 + height / 8};
	}
	return {Touch::tap, center_x, center_y, center_x, center_y};
}

lv_obj_t* open_page() {
	for (const char* name : kPages) {
		lv_obj_t* page = lv_obj_find_by_name(lv_screen_active(), name);
		if (page && shown(page)) {
			return page;
		}
	}
	return nullptr;
}

template <typename Pass>
bool stores(airgrep_connection& device, Pass pass,
			bool (*expected)(const display::UiSettings&)) {
	bool asked = false;
	return check::eventually([&] {
		pass(0);
		if (!asked) {
			device.connection.read_settings(display::kSettingsKey);
			asked = true;
		}
		const auto bytes = device.connection.settings_read();
		display::UiSettings stored;
		if (!bytes || bytes->size() != sizeof stored) {
			return false;
		}
		asked = false;
		std::memcpy(&stored, bytes->data(), sizeof stored);
		return expected(stored);
	});
}

// The target a touch on the object is taken from, or none: the object
// answers itself, no target lies around it, or the touch bubbles up to it.
lv_obj_t* robbed(lv_obj_t* object) {
	if (!lv_obj_is_clickable(object) || answers(object) || !shown(object)) {
		return nullptr;
	}
	bool bubbles = true;
	for (lv_obj_t* around = object; around;
		 around = lv_obj_get_parent(around)) {
		if (around != object && answers(around)) {
			return bubbles ? nullptr : around;
		}
		bubbles = bubbles && lv_obj_is_event_bubble(around);
	}
	return nullptr;
}

std::string described(lv_obj_t* object) {
	std::string path;
	for (lv_obj_t* at = object; at; at = lv_obj_get_parent(at)) {
		const char* name = lv_obj_get_name(at);
		const char* kind = lv_obj_get_class(at)->name;
		path.insert(0, path.empty() ? "" : "/");
		path.insert(0, name ? name : kind ? kind : "object");
	}
	return path;
}

struct Audit {
	int targets = 0, findings = 0;
};

void audit(const char* page, lv_obj_t* object, Audit& found) {
	found.targets += shown(object) && answers(object);
	if (shown(object) &&
		answers(object) != lv_obj_get_user_flag(object, TOUCH_ZONE_FLAG)) {
		std::printf("%s: %s %s\n", page, described(object).c_str(),
					answers(object) ? "takes a tap and is no touch zone"
									: "is a touch zone and takes no tap");
		found.findings++;
	}
	if (lv_obj_t* target = robbed(object)) {
		lv_area_t area;
		lv_obj_get_coords(object, &area);
		std::printf("%s: %s takes the touch of %s at %d,%d to %d,%d\n", page,
					described(object).c_str(), described(target).c_str(),
					static_cast<int>(area.x1), static_cast<int>(area.y1),
					static_cast<int>(area.x2), static_cast<int>(area.y2));
		found.findings++;
	}
	for (uint32_t i = 0; i < lv_obj_get_child_count(object); i++) {
		audit(page, lv_obj_get_child(object, static_cast<int32_t>(i)), found);
	}
}

bool has_text(lv_obj_t* object, const char* text) {
	if (lv_obj_check_type(object, &lv_label_class) &&
		std::string_view(lv_label_get_text(object)) == text) {
		return true;
	}
	for (uint32_t i = 0; i < lv_obj_get_child_count(object); i++) {
		if (has_text(lv_obj_get_child(object, static_cast<int32_t>(i)), text)) {
			return true;
		}
	}
	return false;
}

// What the gestures of the page did not leave on the display, counted. A
// touch zone that is not where the finger went leaves another page open,
// another key typed or the sheet short of its end.
int arrived(const Page& page) {
	int findings = 0;
	lv_obj_t* open = nullptr;
	for (const char* name : kPages) {
		lv_obj_t* found = lv_obj_find_by_name(lv_screen_active(), name);
		const bool wanted = page.open && std::string_view(page.open) == name;
		open = wanted ? found : open;
		if (found && wanted != shown(found) && (wanted || !page.open)) {
			std::printf("%s: %s is %s\n", page.name, name,
						wanted ? "not open" : "open");
			findings++;
		}
	}
	if (page.text && open) {
		lv_obj_t* inside = lv_obj_find_by_name(open, page.inside);
		if (!inside || !has_text(inside, page.text)) {
			std::printf("%s: %s does not show %s\n", page.name, page.inside,
						page.text);
			findings++;
		}
	}
	if (page.at_end && open &&
		lv_obj_get_scroll_bottom(lv_obj_find_by_name(open, "sheet")) > 0) {
		std::printf("%s: the sheet is not at its end\n", page.name);
		findings++;
	}
	return findings;
}

// The audit has to find an object that takes a touch: a plain object is
// clickable and passes nothing on.
bool finds_a_planted_thief() {
	lv_obj_t* target = lv_button_create(lv_layer_top());
	lv_obj_add_event_cb(target, [](lv_event_t*) {}, LV_EVENT_CLICKED, nullptr);
	lv_obj_set_user_flag(target, TOUCH_ZONE_FLAG, true);
	lv_obj_create(target);
	lv_obj_update_layout(target);
	Audit found;
	audit("planted", target, found);
	lv_obj_delete(target);
	return found.findings == 1;
}
}

int main() {
	const airgrep_display_api* display = airgrep_display_get_api(
		AIRGREP_DISPLAY_ABI, sizeof(airgrep_display_api));
	display->load_zones(AIRGREP_TIME_ZONE_TABLE);
	// A manual zone, so the Time zone row takes its tap. A light sensor, so
	// System has its brightness rows.
	airgrep_connection* connection =
		airgrep_connect_fixture("advisory zone=Europe/Berlin light-sensor");
	airgrep_watch(connection, 20);
	const auto pass = [&](uint32_t display_ms) {
		display->follow(connection, device::fixtures::kSerial);
		display->step(display_ms);
	};
	airgrep_status status{};
	const auto deadline = std::chrono::steady_clock::now() + 5s;
	while (status.pictures_read < 3 && status.phase != AIRGREP_ENDED &&
		   std::chrono::steady_clock::now() < deadline) {
		pass(0);
		std::this_thread::sleep_for(1ms);
		airgrep_status_of(connection, &status);
	}
	int findings = status.pictures_read < 3;
	if (findings) {
		std::printf("The device sent nothing: %s\n", status.error);
	}
	if (!findings && !finds_a_planted_thief()) {
		std::printf("The audit misses an object that takes a touch\n");
		findings++;
	}
	const auto settle = [&] {
		for (uint32_t at = 0; at < kSettleMs; at += kStepMs) {
			pass(kStepMs);
		}
	};
	const auto touch = [&](Finger::Move move, lv_obj_t* object) {
		const Touch gesture = touch_of(move, object);
		(void)display->clicked();
		for (uint32_t at = 0; at < gestures::kGestureMs; at += kStepMs) {
			gestures::touch(*display, gesture, at);
			pass(kStepMs);
		}
		return display->clicked();
	};
	// Only a touch zone clicks: a tap on it, not a swipe of a traffic row or a
	// tap on the radar, which takes none.
	const auto clicks = [&](const char* page, const char* name,
							Finger::Move move, lv_obj_t* object,
							bool zone = true) {
		const bool expected = zone && move == Finger::tap;
		if (touch(move, object) != expected) {
			std::printf("%s: %s %s\n", page, name,
						expected ? "gives no click" : "clicks");
			findings++;
		}
	};
	clicks("home", "the radar", Finger::tap, object_of(Finger{{"radar"}}),
		   false);
	// A button at the end of its steps takes no tap and gives no click. The
	// other button of the pair goes back as many steps.
	const auto silent_at_end = [&](const char* page, const Finger& end,
								   const Finger& back) {
		int steps = 0;
		for (; steps < 10 && lv_obj_is_clickable(object_of(end)); steps++) {
			touch(Finger::tap, object_of(end));
			settle();
		}
		clicks(page, end.names.back(), Finger::tap, object_of(end), false);
		if (lv_obj_is_clickable(object_of(end))) {
			std::printf("%s: %s takes a tap at its end\n", page,
						end.names.back());
			findings++;
		}
		for (; steps > 0; steps--) {
			touch(Finger::tap, object_of(back));
			settle();
		}
	};
	silent_at_end("home", {{"zoom_out"}}, {{"zoom_in"}});
	silent_at_end("home", {{"zoom_in"}}, {{"zoom_out"}});
	touch(Finger::tap, object_of(Finger{{"header", "touch_left"}}));
	settle();
	for (int drags = 0; drags < 4; drags++) {
		touch(Finger::drag_to_end, object_of(Finger{{"page_system", "sheet"}}));
	}
	settle();
	silent_at_end("system", {{"page_system", "brightness_down"}},
				  {{"page_system", "brightness_up"}});
	silent_at_end("system", {{"page_system", "brightness_up"}},
				  {{"page_system", "brightness_down"}});
	clicks("system", "a scroll from the Licenses row", Finger::drag_to_end,
		   object_of(Finger{{"page_system", "licenses"}}));
	touch(Finger::tap, object_of(Finger{{"header", "touch_left"}}));
	settle();
	for (const Page& page : pages()) {
		if (open_page()) {
			touch(Finger::tap, object_of(Finger{{"header", "touch_left"}}));
			settle();
		}
		for (const Finger& finger : page.fingers) {
			lv_obj_t* object = object_of(finger);
			if (!object || !shown(object)) {
				std::printf("%s: %s is not on the display\n", page.name,
							finger.names.back());
				findings++;
				break;
			}
			if (finger.move != Finger::drag_to_end) {
				clicks(page.name, finger.names.back(), finger.move, object);
			}
			for (int drags = 0;
				 finger.move == Finger::drag_to_end &&
				 lv_obj_get_scroll_bottom(object) > 0 && drags < 4;
				 drags++) {
				if (touch(finger.move, object)) {
					std::printf("%s: a scroll of %s clicks\n", page.name,
								finger.names.back());
					findings++;
				}
			}
		}
		settle();
		if (page.stored && !stores(*connection, pass, page.stored)) {
			std::printf("%s: the device does not store it\n", page.name);
			findings++;
		}
		Audit found;
		audit(page.name, lv_screen_active(), found);
		audit(page.name, lv_layer_top(), found);
		std::printf("%s: %d targets\n", page.name, found.targets);
		findings += found.findings + arrived(page);
	}
	airgrep_watch(connection, 0);
	airgrep_disconnect(connection);
	std::printf("%d places where a tap is lost\n", findings);
	return findings ? 1 : 0;
}
