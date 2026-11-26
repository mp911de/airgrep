#pragma once

#include "hwtest.hpp"
#include "lvgl.h"

namespace hwtest::render {
void periodic(Output& output, lv_display_t* panel, void (*wait_one_tick)());
void scenarios(Output& output, lv_display_t* panel, void (*wait_one_tick)());
void comparison(Output& output, lv_display_t* panel);
void single(Output& output, lv_display_t* panel);
void profile(Output& output, lv_display_t* panel, void (*wait_one_tick)());
void study(Output& output, lv_display_t* panel, void (*wait_one_tick)(),
		   void (*memory)(Output&, const char*), std::optional<unsigned> mask,
		   bool focused);
void accuracy(Output& output, lv_display_t* panel, void (*wait_one_tick)(),
			  unsigned mask);
void publications(Output& output, lv_display_t* panel, void (*wait_one_tick)(),
				  unsigned mask);
void atlas(Output& output, lv_display_t* panel, void (*wait_one_tick)(),
		   unsigned mask);
void recovery(Output& output, lv_display_t* panel, void (*wait_one_tick)(),
			  unsigned mask);
}
