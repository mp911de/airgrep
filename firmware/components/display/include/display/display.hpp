#pragma once

#include "display/view_state.hpp"
#include "lvgl.h"
#include "variant.hpp"

// User interface of the selected display variant. The caller initialises
// LVGL, owns the panel and input drivers and calls from the LVGL thread.

namespace display {
void create(lv_display_t* panel, const Actions& handlers);
void update(const ViewState& model);
}
