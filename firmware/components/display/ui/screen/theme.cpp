#include <optional>

#include "screen.hpp"

namespace display::screen {
namespace {
std::optional<Theme> applied_theme;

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
}

void create_theme() { applied_theme.reset(); }

void show_theme(const ViewState& model) {
	const Theme theme = screen_theme(model);
	apply_theme(theme);
	lv_subject_set_int(subject_theme_dark, theme == Theme::dark);
}
}
