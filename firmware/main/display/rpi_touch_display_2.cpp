#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <charconv>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <optional>

#include "brightness/charger_screen.hpp"
#include "brightness/duty.hpp"
#include "console.h"
#include "display/device_model.hpp"
#include "display/display.hpp"
#include "display/display_panel.hpp"
#include "display/settings_adapter.hpp"
#include "driver/i2c_master.h"
#include "driver/ppa.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_ldo_regulator.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "i2c_bus.h"
#include "sdkconfig.h"
#if CONFIG_AIRGREP_DISPLAY_DEBUG
#include "display/render_monitor.hpp"
#endif

namespace {
constexpr char TAG[] = "touch-display-2";
// The panel scans 720 by 1280 pixels, in portrait. The device is used in
// landscape, so the picture is rotated on its way to the panel.
constexpr int kPanelWidth = 720, kPanelHeight = 1280;
static_assert(display::WIDTH == kPanelHeight && display::HEIGHT == kPanelWidth,
			  "the display variant does not have the size of this panel");
static_assert(configTICK_RATE_HZ >= 1000,
			  "the display task sleeps in milliseconds");
i2c_master_dev_handle_t touch;
i2c_master_dev_handle_t panel_mcu;
esp_lcd_panel_handle_t lcd;
lv_color16_t* frame_buffer;
display::ViewState view_state;
brightness::ChargerScreen charger_screen;

constexpr display::Actions kActions{
	.set_theme = display::set_theme,
	.set_track_history = display::set_track_history,
	.set_symbol_style = display::set_symbol_style,
	.set_conflict_indicator = display::set_conflict_indicator,
	.set_radar_range = display::set_radar_range,
	.set_brightness_mode = display::set_brightness_mode,
	.set_brightness_step =
		[](uint8_t step) {
			display::set_brightness_step(step, view_state.light_sensor);
		},
};

constexpr uint8_t kBacklightRegister = 3;
constexpr uint8_t kBacklightEnable = 0x80;
constexpr uint8_t kBrightestDuty = 31;
constexpr uint8_t backlight_value(uint8_t duty) {
	return duty ? static_cast<uint8_t>(kBacklightEnable | duty) : 0;
}

// The duty cycle of each step by hand, chosen by eye.
constexpr uint8_t kManualDuty[]{1, 2, 3, 5, 7, 10, 14, 18, 22, 31};
static_assert(std::size(kManualDuty) == display::kBrightnessSteps);

uint8_t backlight_target_duty() {
	return kManualDuty[view_state.settings.brightness_step_in_use(
						   view_state.light_sensor) -
					   1];
}

esp_err_t add_device(i2c_master_bus_handle_t bus, uint8_t address,
					 i2c_master_dev_handle_t* device) {
	i2c_device_config_t config{};
	config.device_address = address;
	config.scl_speed_hz = 100000;
	return i2c_master_bus_add_device(bus, &config, device);
}

esp_err_t write_panel_reg(uint8_t reg, uint8_t value) {
	const uint8_t bytes[]{reg, value};
	return i2c_master_transmit(panel_mcu, bytes, sizeof bytes, 50);
}

// The panel MCU keeps its backlight through a restart, so the display task
// must not light it again once it is blanked.
std::atomic<bool> blanked;

void blank_backlight() {
	blanked = true;
	ESP_ERROR_CHECK_WITHOUT_ABORT(write_panel_reg(kBacklightRegister, 0));
}

constexpr uint32_t kPanelStartDelayMs = 150;
constexpr uint32_t kInstallScreenMs = 1000;
constexpr uint32_t kStartupScreenMs = 2000;
std::atomic<bool> panel_running, install_requested;
SemaphoreHandle_t dark;

// The duty cycle set by the brightness command, or -1 for none.
std::atomic<int> console_duty{-1};

int brightness_command(int argc, char** argv) {
	if (argc == 1) {
		console_duty = -1;
		std::puts("brightness: back to the steps");
		return 0;
	}
	int duty{};
	const char* end = argv[1] + std::strlen(argv[1]);
	const auto parsed = std::from_chars(argv[1], end, duty);
	if (argc != 2 || parsed.ec != std::errc{} || parsed.ptr != end ||
		duty < 0 || duty > int{kBrightestDuty}) {
		std::printf("brightness: a duty of 0 to %d, or nothing for the steps\n",
					kBrightestDuty);
		return 1;
	}
	console_duty = duty;
	return 0;
}

void read_touch(lv_indev_t*, lv_indev_data_t* data) {
	static lv_point_t point{};
	static bool down{};
	const uint8_t status_reg[]{0x81, 0x4e};
	uint8_t report[9]{};
	if (i2c_master_transmit_receive(touch, status_reg, sizeof status_reg,
									report, sizeof report, 20) != ESP_OK) {
		down = false;
	} else if (report[0] & 0x80) {
		const int x = report[2] | (report[3] << 8);
		const int y = report[4] | (report[5] << 8);
		down = report[0] & 15;
		if (down) {
			point = {x, y};
		}
		const uint8_t ack[]{0x81, 0x4e, 0};
		if (i2c_master_transmit(touch, ack, sizeof ack, 20) != ESP_OK) {
			down = false;
		}
	}
	data->point = point;
	data->state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

ppa_client_handle_t rotator;

// lv_display_rotate_area and the pixel accelerator both turn a picture
// counterclockwise by the angle of the same name.
constexpr ppa_srm_rotation_angle_t accelerator_angle(
	lv_display_rotation_t rotation) {
	switch (rotation) {
		case LV_DISPLAY_ROTATION_90:
			return PPA_SRM_ROTATION_ANGLE_90;
		case LV_DISPLAY_ROTATION_180:
			return PPA_SRM_ROTATION_ANGLE_180;
		case LV_DISPLAY_ROTATION_270:
			return PPA_SRM_ROTATION_ANGLE_270;
		default:
			return PPA_SRM_ROTATION_ANGLE_0;
	}
}

// RPI Display 2 is 720x1280 (Portrait orientation) so we need to rotate it.
// LVGL renders the landscape picture into a buffer of its own. The pixel
// accelerator rotates each changed area into the frame buffer of the panel.
void flush(lv_display_t* lvgl_display, const lv_area_t* area, uint8_t* pixels) {
	lv_area_t on_panel = *area;
	lv_display_rotate_area(lvgl_display, &on_panel);
	ppa_srm_oper_config_t rotation{};
	rotation.in.buffer = pixels;
	rotation.in.pic_w = display::WIDTH;
	rotation.in.pic_h = display::HEIGHT;
	rotation.in.block_w = static_cast<uint32_t>(lv_area_get_width(area));
	rotation.in.block_h = static_cast<uint32_t>(lv_area_get_height(area));
	rotation.in.block_offset_x = static_cast<uint32_t>(area->x1);
	rotation.in.block_offset_y = static_cast<uint32_t>(area->y1);
	rotation.in.srm_cm = PPA_SRM_COLOR_MODE_RGB565;
	rotation.out.buffer = frame_buffer;
	rotation.out.buffer_size =
		kPanelWidth * kPanelHeight * sizeof(*frame_buffer);
	rotation.out.pic_w = kPanelWidth;
	rotation.out.pic_h = kPanelHeight;
	rotation.out.block_offset_x = static_cast<uint32_t>(on_panel.x1);
	rotation.out.block_offset_y = static_cast<uint32_t>(on_panel.y1);
	rotation.out.srm_cm = PPA_SRM_COLOR_MODE_RGB565;
	rotation.rotation_angle =
		accelerator_angle(lv_display_get_rotation(lvgl_display));
	rotation.scale_x = 1;
	rotation.scale_y = 1;
	rotation.mode = PPA_TRANS_MODE_BLOCKING;
	ESP_ERROR_CHECK(ppa_do_scale_rotate_mirror(rotator, &rotation));
	lv_display_flush_ready(lvgl_display);
}

struct InitCommand {
	uint8_t command, value;
};
constexpr InitCommand kPanelInit[]{
#include "ili9881_5inch.inc"
};

esp_err_t panel_bus(i2c_master_bus_handle_t* bus) {
#if CONFIG_AIRGREP_I2C_BUS_DISPLAY
	*bus = i2c_bus_handle();
	return *bus ? ESP_OK : ESP_ERR_INVALID_STATE;
#else
	i2c_master_bus_config_t config{};
	config.i2c_port = CONFIG_AIRGREP_DISPLAY_I2C_PORT;
	config.sda_io_num = gpio_num_t(CONFIG_AIRGREP_PIN_DISPLAY_SDA);
	config.scl_io_num = gpio_num_t(CONFIG_AIRGREP_PIN_DISPLAY_SCL);
	config.clk_source = I2C_CLK_SRC_DEFAULT;
	config.glitch_ignore_cnt = 7;
	return i2c_new_master_bus(&config, bus);
#endif
}

esp_err_t reset_panel() {
	i2c_master_bus_handle_t bus{};
	ESP_RETURN_ON_ERROR(panel_bus(&bus), TAG, "I2C bus");

	esp_err_t detected = ESP_ERR_NOT_FOUND;
	for (unsigned attempt = 0; attempt < 20; ++attempt) {
		detected = i2c_master_probe(bus, 0x45, 50);
		if (detected == ESP_OK) {
			break;
		}
		(void)usleep(100 * 1000);
	}
	if (detected != ESP_OK) {
		ESP_LOGE(
			TAG,
			"I2C probe: onboard codec 0x18 %s, panel 0x45 %s, touch 0x5d %s",
			esp_err_to_name(i2c_master_probe(bus, 0x18, 50)),
			esp_err_to_name(detected),
			esp_err_to_name(i2c_master_probe(bus, 0x5d, 50)));
		return detected;
	}
	ESP_RETURN_ON_ERROR(add_device(bus, 0x45, &panel_mcu), TAG, "display MCU");
	constexpr uint8_t id_reg = 1;
	uint8_t id{};
	ESP_RETURN_ON_ERROR(i2c_master_transmit(panel_mcu, &id_reg, 1, 50), TAG,
						"check display power and ribbon");
	(void)usleep(6 * 1000);
	ESP_RETURN_ON_ERROR(i2c_master_receive(panel_mcu, &id, 1, 50), TAG,
						"MCU identification");
	ESP_RETURN_ON_FALSE((id & 15) == 8 || (id & 15) == 9, ESP_ERR_NOT_SUPPORTED,
						TAG, "unknown 5-inch panel ID 0x%02x", id);
	ESP_RETURN_ON_ERROR(write_panel_reg(kBacklightRegister, 0), TAG,
						"backlight off");
	ESP_RETURN_ON_ERROR(write_panel_reg(2, 0), TAG, "assert reset");
	(void)usleep(20 * 1000);
	ESP_RETURN_ON_ERROR(write_panel_reg(2, 3), TAG,
						"release LCD and touch reset");
	(void)usleep(50 * 1000);
	ESP_RETURN_ON_ERROR(add_device(bus, 0x5d, &touch), TAG, "GT911");
	ESP_RETURN_ON_ERROR(i2c_master_probe(bus, 0x5d, 50), TAG, "probe GT911");
	ESP_LOGI(TAG, "Touch Display 2 revision 0x%02x and GT911 detected", id);
	return ESP_OK;
}
esp_err_t show_black() {
	std::fill_n(frame_buffer, kPanelWidth * kPanelHeight, lv_color16_t{});
	return esp_lcd_panel_draw_bitmap(lcd, 0, 0, kPanelWidth, kPanelHeight,
									 frame_buffer);
}

esp_err_t init_panel() {
	ESP_RETURN_ON_ERROR(reset_panel(), TAG, "panel reset");
	esp_ldo_channel_config_t power{};
	power.chan_id = 3;
	power.voltage_mv = 2500;
	esp_ldo_channel_handle_t rail{};
	ESP_RETURN_ON_ERROR(esp_ldo_acquire_channel(&power, &rail), TAG,
						"DSI PHY power");
	esp_lcd_dsi_bus_config_t dsi_config{};
	dsi_config.num_data_lanes = 2;
	dsi_config.lane_bit_rate_mbps = 1000;
	esp_lcd_dsi_bus_handle_t dsi{};
	ESP_RETURN_ON_ERROR(esp_lcd_new_dsi_bus(&dsi_config, &dsi), TAG,
						"DSI host");
	esp_lcd_panel_io_handle_t io{};
	esp_lcd_dbi_io_config_t dbi{};
	dbi.lcd_cmd_bits = 8;
	dbi.lcd_param_bits = 8;
	ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_dbi(dsi, &dbi, &io), TAG, "DCS");
	for (auto [command, value] : kPanelInit) {
		const uint8_t page[]{0x98, 0x81, value};
		const bool select_page = command == 0xff;
		ESP_RETURN_ON_ERROR(
			esp_lcd_panel_io_tx_param(io, command, select_page ? page : &value,
									  select_page ? 3 : 1),
			TAG, "panel init");
	}
	const uint8_t zero = 0;
	ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, 0x35, &zero, 1), TAG,
						"tear mode");
	ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, 0x11, nullptr, 0), TAG,
						"sleep out");
	(void)usleep(120 * 1000);
	esp_lcd_dpi_panel_config_t dpi{};
	// Match the 240 MHz source divided by three to avoid horizontal timing
	// compensation.
	dpi.dpi_clock_freq_mhz = 80.0F;
	dpi.in_color_format = LCD_COLOR_FMT_RGB565;
	dpi.out_color_format = LCD_COLOR_FMT_RGB888;
	dpi.video_timing.h_size = kPanelWidth;
	dpi.video_timing.v_size = kPanelHeight;
	dpi.video_timing.hsync_front_porch = 110;
	dpi.video_timing.hsync_pulse_width = 2;
	dpi.video_timing.hsync_back_porch = 105;
	dpi.video_timing.vsync_front_porch = 100;
	dpi.video_timing.vsync_pulse_width = 2;
	dpi.video_timing.vsync_back_porch = 100;
	ESP_RETURN_ON_ERROR(esp_lcd_new_panel_dpi(dsi, &dpi, &lcd), TAG, "DPI");
	void* buffer{};
	ESP_RETURN_ON_ERROR(esp_lcd_dpi_panel_get_frame_buffer(lcd, 1, &buffer),
						TAG, "frame buffer");
	frame_buffer = static_cast<lv_color16_t*>(buffer);
	ESP_RETURN_ON_ERROR(show_black(), TAG, "black frame");
	ESP_RETURN_ON_ERROR(esp_lcd_panel_init(lcd), TAG, "start frame_buffer");
	ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, 0x29, nullptr, 0), TAG,
						"display on");
	return esp_register_shutdown_handler(blank_backlight);
}
}  // namespace

static void run_display(void*) {
	vTaskDelay(pdMS_TO_TICKS(kPanelStartDelayMs));
	if (init_panel() != ESP_OK) {
		vTaskDelete(nullptr);
		return;
	}
	lv_init();
	lv_tick_set_cb(
		[] { return static_cast<uint32_t>(esp_timer_get_time() / 1000); });
	auto* lvgl_display = lv_display_create(kPanelWidth, kPanelHeight);
	ESP_ERROR_CHECK(lvgl_display ? ESP_OK : ESP_ERR_NO_MEM);
	lv_display_set_rotation(lvgl_display, LV_DISPLAY_ROTATION_90);
	ppa_client_config_t accelerator{};
	accelerator.oper_type = PPA_OPERATION_SRM;
	ESP_ERROR_CHECK(ppa_register_client(&accelerator, &rotator));
	// LVGL checks the buffer with portrait rows and renders landscape rows,
	// each padded to LV_DRAW_BUF_STRIDE_ALIGN.
	const size_t bytes = std::max(
		lv_draw_buf_width_to_stride(kPanelWidth, LV_COLOR_FORMAT_RGB565) *
			kPanelHeight,
		lv_draw_buf_width_to_stride(display::WIDTH, LV_COLOR_FORMAT_RGB565) *
			display::HEIGHT);
	void* pixels = heap_caps_aligned_calloc(
		LV_DRAW_BUF_ALIGN, 1, bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
	ESP_ERROR_CHECK(pixels ? ESP_OK : ESP_ERR_NO_MEM);
	lv_display_set_color_format(lvgl_display, LV_COLOR_FORMAT_RGB565);
	lv_display_set_buffers(lvgl_display, pixels, nullptr, bytes,
						   LV_DISPLAY_RENDER_MODE_DIRECT);
	ESP_ERROR_CHECK(lv_display_get_buf_active(lvgl_display)
						? ESP_OK
						: ESP_ERR_INVALID_SIZE);
	lv_display_set_flush_cb(lvgl_display, flush);
#if CONFIG_AIRGREP_DISPLAY_DEBUG
	ESP_ERROR_CHECK(display::monitor_rendering(lvgl_display));
#endif
	auto* input = lv_indev_create();
	ESP_ERROR_CHECK(input ? ESP_OK : ESP_ERR_NO_MEM);
	lv_indev_set_type(input, LV_INDEV_TYPE_POINTER);
	lv_indev_set_display(input, lvgl_display);
	lv_indev_set_read_cb(input, read_touch);
	uint8_t duty = 0;
	uint8_t written_backlight_value = 0;
	const auto set_duty = [&](uint8_t shown) {
		duty = shown;
		const uint8_t value = backlight_value(duty);
		if (value != written_backlight_value && !blanked &&
			write_panel_reg(kBacklightRegister, value) == ESP_OK) {
			written_backlight_value = value;
		}
	};
	display::Mode drawn_mode = display::Mode::on;
	bool stale = false;
	const auto show = [&](display::Mode mode) {
		display::ViewState shown = view_state;
		shown.mode = mode;
		display::update(shown);
		drawn_mode = mode;
		stale = false;
	};
	uint32_t startup_since = lv_tick_get();
	// Switching on from off or charger mode shows black, then the startup
	// screen, then lights it.
	const auto show_model = [&](bool installing) {
		const display::Mode was = view_state.mode;
		const display::ViewState* changed = display::update_model(
			lv_tick_elaps(startup_since) < kStartupScreenMs, installing);
		if (!changed) {
			return;
		}
		const bool switched_on =
			(was == display::Mode::off || was == display::Mode::charger) &&
			(changed->mode == display::Mode::on ||
			 changed->mode == display::Mode::starting);
		if (switched_on) {
			startup_since = lv_tick_get();
			if (const display::ViewState* restarted =
					display::update_model(true, installing)) {
				changed = restarted;
			}
		}
		view_state = *changed;
		view_state.brightness_adjustable = true;
		stale = true;
		if (switched_on) {
			ESP_ERROR_CHECK_WITHOUT_ABORT(show_black());
			show(view_state.mode);
			lv_refr_now(lvgl_display);
			set_duty(backlight_target_duty());
		}
	};
	display::create(lvgl_display, display::with_device_settings(kActions));
	show_model(false);
	show(view_state.mode);
	lv_refr_now(lvgl_display);
	if (view_state.mode != display::Mode::off) {
		set_duty(backlight_target_duty());
		ESP_LOGI(TAG, "Backlight on after first %dx%d frame", display::WIDTH,
				 display::HEIGHT);
	}
	std::optional<uint32_t> installing_since;
	panel_running = true;
	for (;;) {
		if (!installing_since && install_requested) {
			installing_since = lv_tick_get();
		}
		if (installing_since &&
			lv_tick_elaps(*installing_since) >= kInstallScreenMs) {
			blank_backlight();
			ESP_ERROR_CHECK_WITHOUT_ABORT(show_black());
#if CONFIG_AIRGREP_DISPLAY_DEBUG
			display::stop_monitoring();
#endif
			xSemaphoreGive(dark);
			vTaskSuspend(nullptr);
		}
		show_model(installing_since.has_value());
		const bool charger_screen_shown = charger_screen.shown(
			view_state.mode == display::Mode::charger,
			lv_indev_get_state(input) == LV_INDEV_STATE_PRESSED,
			view_state.health_bits, lv_tick_get());
		const bool screen_lit =
			installing_since ||
			(view_state.mode != display::Mode::off && charger_screen_shown);
		// A black screen is drawn again before it lights. A dark one renders
		// nothing.
		if (screen_lit && drawn_mode == display::Mode::off) {
			show(view_state.mode);
			lv_refr_now(lvgl_display);
		} else if (screen_lit && stale) {
			show(view_state.mode);
		}
		const uint8_t ramped = brightness::ramp_duty(
			screen_lit, drawn_mode == display::Mode::charger, duty,
			backlight_target_duty());
		if (!screen_lit && !ramped && drawn_mode != display::Mode::off) {
			show(display::Mode::off);
			lv_refr_now(lvgl_display);
		}
		const int from_console = console_duty;
		set_duty(from_console >= 0 ? static_cast<uint8_t>(from_console)
								   : ramped);
		vTaskDelay(pdMS_TO_TICKS(
			std::clamp<uint32_t>(lv_timer_handler(), 1, LV_DEF_REFR_PERIOD)));
	}
}

void display::hand_over() {
	if (!panel_running || blanked) {
		return;
	}
	install_requested = true;
	xSemaphoreTake(dark, portMAX_DELAY);
}

esp_err_t display::start_panel() {
	ESP_RETURN_ON_ERROR(display::subscribe_model(), TAG, "model");
	dark = xSemaphoreCreateBinary();
	ESP_RETURN_ON_FALSE(dark, ESP_ERR_NO_MEM, TAG, "handover");
	return xTaskCreate(run_display, "display", 16384, nullptr, 5, nullptr) ==
				   pdPASS
			   ? ESP_OK
			   : ESP_ERR_NO_MEM;
}

esp_err_t display::register_panel_commands() {
	esp_console_cmd_t command{};
	command.command = "brightness";
	command.help =
		"Set the backlight to a duty of 0 to 31. Without a duty, return to "
		"the brightness steps.";
	command.hint = "[<duty>]";
	command.func = brightness_command;
	ESP_RETURN_ON_ERROR(console_register(&command), TAG, "brightness");
#if CONFIG_AIRGREP_DISPLAY_DEBUG
	ESP_RETURN_ON_ERROR(display::register_render_monitor_command(), TAG,
						"display");
#endif
	return ESP_OK;
}
