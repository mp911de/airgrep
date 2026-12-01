#pragma once

#include "display/view_state.hpp"
#include "lvgl.h"
#include "variant.hpp"

namespace display {
void create(lv_display_t* panel, const Actions& handlers);
void update(const ViewState& model);
}
