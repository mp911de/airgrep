#include "render_monitor.hpp"

#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "console.h"
#include "display/render_stats.hpp"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "soc/dma2d_struct.h"
#include "soc/ppa_struct.h"

namespace {
constexpr char TAG[] = "render-monitor";
constexpr int64_t kStoppedUs = 1'000'000;
constexpr uint32_t kAliveMs = 100;
constexpr uint64_t kWatchUs = 250'000;

// The LVGL thread writes, the console and the watch read.
portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
display::RenderStats stats;
// The area of the last flush, as LVGL renders it and as the panel scans it.
lv_area_t flushed{}, flushed_on_panel{};
lv_display_t* monitored;
esp_timer_handle_t watch_timer;

void enter(display::RenderPhase phase) {
	const int64_t now_us = esp_timer_get_time();
	taskENTER_CRITICAL(&lock);
	stats.enter(phase, now_us);
	taskEXIT_CRITICAL(&lock);
}

display::RenderReading read() {
	const int64_t now_us = esp_timer_get_time();
	taskENTER_CRITICAL(&lock);
	const display::RenderReading reading = stats.read(now_us);
	taskEXIT_CRITICAL(&lock);
	return reading;
}

constexpr const char* name(display::RenderPhase phase) {
	switch (phase) {
		case display::RenderPhase::render:
			return "render";
		case display::RenderPhase::flush:
			return "flush";
		default:
			return "idle";
	}
}

void on_event(lv_event_t* event) {
	switch (lv_event_get_code(event)) {
		case LV_EVENT_RENDER_START:
		case LV_EVENT_FLUSH_FINISH:
			enter(display::RenderPhase::render);
			break;
		case LV_EVENT_FLUSH_START: {
			const lv_area_t area =
				*static_cast<const lv_area_t*>(lv_event_get_param(event));
			lv_area_t on_panel = area;
			lv_display_rotate_area(monitored, &on_panel);
			taskENTER_CRITICAL(&lock);
			flushed = area;
			flushed_on_panel = on_panel;
			taskEXIT_CRITICAL(&lock);
			enter(display::RenderPhase::flush);
			break;
		}
		default:
			enter(display::RenderPhase::idle);
			break;
	}
}

void alive(lv_timer_t*) {
	const int64_t now_us = esp_timer_get_time();
	taskENTER_CRITICAL(&lock);
	stats.alive(now_us);
	taskEXIT_CRITICAL(&lock);
}

struct Flushed {
	lv_area_t area, on_panel;
};

Flushed last_flush() {
	taskENTER_CRITICAL(&lock);
	const Flushed last{flushed, flushed_on_panel};
	taskEXIT_CRITICAL(&lock);
	return last;
}

// Raw register values, decoded with soc/ppa_struct.h and soc/dma2d_struct.h
// of the ESP-IDF in use.
void print_hardware() {
	const Flushed last = last_flush();
	std::printf("%-*s (%" PRId32 ",%" PRId32 ")-(%" PRId32 ",%" PRId32
				"), on panel (%" PRId32 ",%" PRId32 ")-(%" PRId32 ",%" PRId32
				")\n",
				CONSOLE_LABEL_WIDTH, "Last flush", last.area.x1, last.area.y1,
				last.area.x2, last.area.y2, last.on_panel.x1, last.on_panel.y1,
				last.on_panel.x2, last.on_panel.y2);
	std::printf("%-*s int_raw %08" PRIx32 " int_st %08" PRIx32
				" int_ena %08" PRIx32 "\n",
				CONSOLE_LABEL_WIDTH, "PPA", PPA.int_raw.val, PPA.int_st.val,
				PPA.int_ena.val);
	std::printf("%-*s sr_param_err_st %08" PRIx32 " sr_status %08" PRIx32
				" blend_st %08" PRIx32 "\n",
				CONSOLE_LABEL_WIDTH, "", PPA.sr_param_err_st.val,
				PPA.sr_status.val, PPA.blend_st.val);
	int channel = 0;
	for (const auto& out : DMA2D.out_channel) {
		std::printf(
			"2D-DMA out %d     int_raw %08" PRIx32 " int_ena %08" PRIx32
			" state %08" PRIx32 " fifo %08" PRIx32 " peri %08" PRIx32 "\n",
			channel++, out.out_int_raw.val, out.out_int_ena.val,
			out.out_state.val, out.outfifo_status.val, out.out_peri_sel.val);
	}
	channel = 0;
	for (const auto& in : DMA2D.in_channel) {
		std::printf("2D-DMA in %d      int_raw %08" PRIx32 " int_ena %08" PRIx32
					" state %08" PRIx32 " fifo %08" PRIx32 " peri %08" PRIx32
					"\n",
					channel++, in.in_int_raw.val, in.in_int_ena.val,
					in.in_state.val, in.infifo_status.val, in.in_peri_sel.val);
	}
	std::printf("%-*s axi_err %08" PRIx32 "\n", CONSOLE_LABEL_WIDTH, "2D-DMA",
				DMA2D.axi_err.val);
}

void watch(void*) {
	static int64_t stopped_us;
	const display::RenderReading reading = read();
	if (reading.silent_us >= kStoppedUs) {
		if (!stopped_us) {
			const Flushed last = last_flush();
			ESP_LOGE(TAG,
					 "LVGL thread stopped in %s after frame %" PRIu32
					 ", last flush (%" PRId32 ",%" PRId32 ")-(%" PRId32
					 ",%" PRId32 "), PPA int_raw %08" PRIx32
					 " sr_param_err_st %08" PRIx32 " sr_status %08" PRIx32,
					 name(reading.phase), reading.frames, last.area.x1,
					 last.area.y1, last.area.x2, last.area.y2, PPA.int_raw.val,
					 PPA.sr_param_err_st.val, PPA.sr_status.val);
		}
		stopped_us = reading.silent_us;
	} else if (stopped_us) {
		ESP_LOGW(TAG, "LVGL thread runs again after %lld ms",
				 static_cast<long long>(stopped_us / 1000));
		stopped_us = 0;
	}
}

void print_times(const char* label, uint32_t last_us, uint32_t longest_us) {
	std::printf("%-*s %u.%u ms, longest %u.%u ms\n", CONSOLE_LABEL_WIDTH, label,
				static_cast<unsigned>(last_us / 1000),
				static_cast<unsigned>(last_us % 1000 / 100),
				static_cast<unsigned>(longest_us / 1000),
				static_cast<unsigned>(longest_us % 1000 / 100));
}

int display_command(int argc, char** argv) {
	if (argc == 2 && std::strcmp(argv[1], "--dump") == 0) {
		std::puts("display: saving a core dump of every task, then restarting");
		std::abort();
	}
	if (argc != 1) {
		std::puts("usage: display [--dump]");
		return 1;
	}
	const display::RenderReading reading = read();
	std::printf("%-*s %s\n", CONSOLE_LABEL_WIDTH, "Phase", name(reading.phase));
	std::printf("%-*s %lld ms%s\n", CONSOLE_LABEL_WIDTH, "Silent",
				static_cast<long long>(reading.silent_us / 1000),
				reading.silent_us >= kStoppedUs ? ", STOPPED" : "");
	std::printf("%-*s %u\n", CONSOLE_LABEL_WIDTH, "Frames",
				static_cast<unsigned>(reading.frames));
	std::printf("%-*s %u fps\n", CONSOLE_LABEL_WIDTH, "Frame rate",
				static_cast<unsigned>(reading.fps));
	print_times("Render", reading.render_us, reading.longest_render_us);
	print_times("Flush", reading.flush_us, reading.longest_flush_us);
	print_hardware();
	return 0;
}
}

esp_err_t display::monitor_rendering(lv_display_t* panel) {
	monitored = panel;
	for (const lv_event_code_t code :
		 {LV_EVENT_RENDER_START, LV_EVENT_FLUSH_START, LV_EVENT_FLUSH_FINISH,
		  LV_EVENT_RENDER_READY}) {
		lv_display_add_event_cb(panel, on_event, code, nullptr);
	}
	ESP_RETURN_ON_FALSE(lv_timer_create(alive, kAliveMs, nullptr),
						ESP_ERR_NO_MEM, TAG, "alive timer");
	esp_timer_create_args_t args{};
	args.callback = watch;
	args.name = "render-watch";
	ESP_RETURN_ON_ERROR(esp_timer_create(&args, &watch_timer), TAG,
						"watch timer");
	return esp_timer_start_periodic(watch_timer, kWatchUs);
}

void display::stop_monitoring() {
	ESP_ERROR_CHECK_WITHOUT_ABORT(esp_timer_stop(watch_timer));
}

esp_err_t display::register_render_monitor_command() {
	esp_console_cmd_t command{};
	command.command = "display";
	command.help =
		"Show the phase LVGL is in, how long its thread has been silent, the "
		"frame rate and the render and flush times. --dump saves a core dump "
		"of every task and restarts.";
	command.hint = "[--dump]";
	command.func = display_command;
	return console_register(&command);
}
