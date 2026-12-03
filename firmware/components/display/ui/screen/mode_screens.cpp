#include <algorithm>
#include <cstdio>
#include <cstring>
#include <optional>
#include <ranges>
#include <string_view>

#include "greetings.hpp"
#include "screen.hpp"
#include "widgets/radar/radar.h"
#include "widgets/radar/radar_outline.h"

namespace display::screen {
namespace {
constexpr int32_t CHARGER_FILL_MIN = P8;
constexpr uint32_t WELCOME_WARMUP_MS = 2000;

lv_obj_t* transient_mode_screen;
Mode shown_mode = Mode::on;
std::optional<int32_t> charger_fill_percent;

struct WelcomeWarmup {
	lv_timer_t* timer{};
	uint32_t started{};
	unsigned bucket{};
	bool simple{};
	bool symbols_done{}, recovery_done{}, recovery_turn{};
};
WelcomeWarmup welcome;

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
					  return model.own_ship.callsign[0] != '\0' ||
							 !candidate.contains(placeholder);
				  });
	const auto count = static_cast<uint32_t>(std::ranges::distance(usable));
	if (count == 0) {
		return {};
	}
	return *std::ranges::next(usable.begin(), static_cast<std::ptrdiff_t>(
												  model.greeting_seed % count));
}

void warm_radar(lv_timer_t* timer) {
	auto* panel = static_cast<lv_display_t*>(lv_timer_get_user_data(timer));
	if (lv_tick_elaps(welcome.started) >= WELCOME_WARMUP_MS ||
		(welcome.symbols_done && welcome.recovery_done)) {
		lv_timer_pause(timer);
		return;
	}
	if (!welcome.recovery_done &&
		(welcome.symbols_done || welcome.recovery_turn)) {
		welcome.recovery_done =
			!radar_warm_recovery_next(lv_obj_find_by_name(home, "radar"));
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
						{model.device.name, " · ", model.device.version});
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
		set_text_if_changed(label, {text.substr(0, at), model.own_ship.callsign,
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
	if (model.battery.status == charger::BatteryStatus::full) {
		set_text_if_changed(text, {lv_tr("fully_charged")});
	} else if (!model.battery.to_full_min) {
		set_text_if_changed(text, {lv_tr("charging")});
	} else {
		char duration[16];
		(void)std::snprintf(duration, sizeof(duration), "%u:%02u",
							*model.battery.to_full_min / 60u,
							*model.battery.to_full_min % 60u);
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
}

void create_mode_screens() {
	welcome = {};
	shown_mode = Mode::on;
	transient_mode_screen = nullptr;
	charger_fill_percent.reset();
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
}
