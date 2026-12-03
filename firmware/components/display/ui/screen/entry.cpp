#include <algorithm>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "screen.hpp"
#include "widgets/entry_field/entry_field.h"
#include "widgets/keyboard/keyboard.h"

namespace display::screen {
namespace {
std::vector<Entry*> entries;

bool update_stored_entry(Entry& entry, const char* value) {
	if (lv_obj_get_child_count(entry.field) != 0 &&
		std::strncmp(entry.stored, value, sizeof(entry.stored) - 1) == 0) {
		return false;
	}
	(void)std::snprintf(entry.stored, sizeof(entry.stored), "%s", value);
	show_entry(entry);
	return true;
}

void open_entry(lv_event_t* event) {
	Entry& entry = *static_cast<Entry*>(lv_event_get_user_data(event));
	entry.typed = false;
	show_entry(entry);
	navigate(entry.page);
}

void key_tapped(lv_obj_t* keys, int key) {
	const auto found = std::ranges::find(entries, keys, &Entry::keys);
	if (found == entries.end()) {
		return;
	}
	Entry& entry = **found;
	if (key == KEYBOARD_KEY_SAVE) {
		entry.save(entry.draft);
		navigate(parent(entry.page));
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
	if (entry.typed_key) {
		entry.typed_key();
	}
}

void save_icao_address(const char* draft) {
	actions.set_own_ship(
		draft[0] ? static_cast<uint32_t>(std::strtoul(draft, nullptr, 16))
				 : settings::kNoAddress);
}
void save_callsign(const char* draft) { actions.set_own_callsign(draft); }
void save_altitude_filter(const char* draft) {
	actions.set_altitude_filter(
		static_cast<uint16_t>(std::strtoul(draft, nullptr, 10)));
}
constexpr uint32_t decimal_digits(uint32_t number) noexcept {
	return number < 10 ? 1 : 1 + decimal_digits(number / 10);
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
Entry altitude_filter{.page = ALTITUDE,
					  .page_name = "page_altitude",
					  .row_name = "altitude_filter",
					  .places = decimal_digits(ALTITUDE_FILTER_MAX_FT),
					  .min_length = 1,
					  .decimal_without_leading_zero = true,
					  .save = save_altitude_filter};
}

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

void bind_entry(Entry& entry) {
	entries.push_back(&entry);
	entry.stored[0] = '\0';
	entry.draft[0] = '\0';
	entry.typed = false;
	entry.field = find(entry.page_name, "field");
	entry.keys = find(entry.page_name, "keys");
	keyboard_set_cb(entry.keys, key_tapped);
	if (!entry.row_name) {
		return;
	}
	lv_obj_t* to_entry = find("page_system", entry.row_name);
	lv_obj_set_clickable(to_entry, true);
	on_tap(to_entry, open_entry, &entry);
}

void create_entries() {
	entries.clear();
	for (Entry* entry : {&icao_address, &callsign, &altitude_filter}) {
		bind_entry(*entry);
	}
}

void show_keyboard_language(const char* language) {
	keyboard_set_layout(callsign.keys, language);
	show_entry(callsign);
}

void show_entries(const OwnShip& own_ship, uint16_t altitude_filter_ft) {
	char address[7]{};
	if (own_ship.address != settings::kNoAddress) {
		(void)std::snprintf(
			address, sizeof(address), "%06X",
			static_cast<unsigned>(own_ship.address & 0xFFFFFFU));
	}
	update_stored_entry(icao_address, address);
	update_stored_entry(callsign, own_ship.callsign);
	publish_text(subject_icao, address[0] ? address : lv_tr("not_set"));
	publish_text(subject_callsign,
				 callsign.stored[0] ? callsign.stored : lv_tr("not_set"));

	char value[sizeof(altitude_filter.stored)];
	(void)std::snprintf(value, sizeof(value), "%u", altitude_filter_ft);
	if (update_stored_entry(altitude_filter, value)) {
		lv_subject_snprintf(subject_altitude_filter, "%s ft", value);
	}
}
}
