#include "hwtest.hpp"

#include <algorithm>
#include <atomic>
#include <bit>
#include <cstdarg>
#include <cstdio>

#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "soc/soc.h"
#if CONFIG_IDF_TARGET_ESP32S3
#include "baro/barometer.hpp"
#include "battery/max17048.hpp"
#include "charger/bq25798.hpp"
#include "device.h"
#include "i2c_expander/tca9534.hpp"
#include "soc/extmem_reg.h"
#include "usb/fusb303.hpp"
#endif

#ifdef HWTEST_BENCHMARKS
#include "benchmark.hpp"
#include "conflicts/conflicts.hpp"
#endif
#ifdef HWTEST_RENDER
#include "display/display.hpp"
#include "esp_app_desc.h"
#include "render_benchmark.hpp"
#include "render_buffer_study.hpp"
#endif

namespace hwtest {
void Output::print(const char* format, ...) {
	va_list arguments{};
	va_start(arguments, format);
	(void)std::vfprintf(stream_, format, arguments);
	va_end(arguments);
	(void)std::fflush(stream_);
}

void Output::report(const char* name, bool pass, const char* detail) {
	print("HWTEST %s %s %s\n", name, pass ? "PASS" : "FAIL", detail);
}

namespace {
constexpr uint32_t kStackBytes = 32 * 1024;

#if CONFIG_AIRGREP_BOARD_PLUS
constexpr int64_t kReadyTimeoutUs = 6000000;

void charger_identity(Output& output) {
	const auto charger = charger::State::copy();
	char detail[32];
	(void)std::snprintf(detail, sizeof detail, "REG48 0x%02X",
						charger.readings.raw[0x48]);
	output.report("charger_identity", charger.identity_known, detail);
}

void battery_identity(Output& output) {
	const auto battery = battery::State::copy();
	char detail[32];
	(void)std::snprintf(detail, sizeof detail, "VERSION 0x%04X",
						battery.raw_version);
	output.report("battery_identity", battery.identity_known, detail);
}

void barometer_identity(Output& output) {
	const auto baro = barometer::State::copy();
	char detail[32];
	(void)std::snprintf(detail, sizeof detail, "CHIP_ID 0x%02X", baro.chip_id);
	output.report("barometer_identity", baro.identity_known, detail);
}

void fusb_identity(Output& output) {
	const auto fusb = fusb::State::copy();
	char detail[32];
	(void)std::snprintf(detail, sizeof detail, "DEVICE_ID 0x%02X",
						fusb.raw_identity);
	output.report("fusb_identity", fusb.identity_known, detail);
}

void expander_identity(Output& output) {
	const auto expander = expander::State::copy();
	char detail[32];
	(void)std::snprintf(detail, sizeof detail, "INPUT_PORT 0x%02X",
						expander.raw_input);
	output.report("expander_identity", expander.identity_known, detail);
}

template <typename State>
bool ready() {
	return is_ready(State::copy());
}

void report_driver_readiness(Output& output, int64_t deadline_us) {
	struct {
		const char* name{};
		bool (*ready)(){};
		int64_t at_us = 0;
	} drivers[] = {{"charger_ready", ready<charger::State>},
				   {"battery_ready", ready<battery::State>},
				   {"barometer_ready", ready<barometer::State>},
				   {"fusb_ready", ready<fusb::State>},
				   {"expander_ready", ready<expander::State>}};
	while (esp_timer_get_time() < deadline_us) {
		bool waiting = false;
		for (auto& driver : drivers) {
			if (!driver.at_us && driver.ready()) {
				driver.at_us = esp_timer_get_time();
			}
			waiting |= !driver.at_us;
		}
		if (!waiting) {
			break;
		}
		vTaskDelay(1);
	}
	for (const auto& driver : drivers) {
		char detail[32];
		(void)std::snprintf(detail, sizeof detail, "%lld ms",
							(long long)(driver.at_us / 1000));
		output.report(driver.name, driver.at_us || driver.ready(),
					  driver.at_us ? detail : "after boot");
	}
}

void drivers_ready(Output& output) { report_driver_readiness(output, 0); }
#endif

#ifdef HWTEST_BENCHMARKS
constexpr uint32_t kBenchmarkSteps = 20;

template <size_t Aircraft>
void engine(Output& output) {
	// The idle tasks must run within the 5 s of the task watchdog.
	const benchmark::Result result =
		benchmark::engine(Aircraft, kBenchmarkSteps, [] { vTaskDelay(1); });
	output.print(
		"alerting %3u aircraft  step least %.1f mean %.1f most %.1f ms  "
		"alerting %u  heap lowest %u KB  stack left %u B\n",
		(unsigned)Aircraft, result.least_us / 1000.0, result.mean_us / 1000.0,
		result.most_us / 1000.0, (unsigned)result.peak_alerted,
		(unsigned)(heap_caps_get_minimum_free_size(MALLOC_CAP_DEFAULT) / 1024),
		(unsigned)uxTaskGetStackHighWaterMark(nullptr));
}

constexpr size_t kSkyAircraft = 200;
constexpr int kCycles = 5;

#if CONFIG_IDF_TARGET_ESP32S3
// The counters of the caches that both cores reach flash and external RAM
// through. What another task fetches meanwhile counts too.
benchmark::Cache caches() {
	return {REG_READ(EXTMEM_IBUS_ACS_CNT_REG),
			REG_READ(EXTMEM_IBUS_ACS_MISS_CNT_REG),
			REG_READ(EXTMEM_DBUS_ACS_CNT_REG),
			REG_READ(EXTMEM_DBUS_ACS_FLASH_MISS_CNT_REG),
			REG_READ(EXTMEM_DBUS_ACS_SPIRAM_MISS_CNT_REG)};
}
constexpr benchmark::Cache (*kCaches)() = caches;
#else
constexpr benchmark::Cache (*kCaches)() = nullptr;
#endif

void stages(Output& output) {
	struct Stage {
		const char* name{};
		uint32_t benchmark::Cycle::* us{};
		benchmark::Cache benchmark::Cycle::* cache{};
		uint32_t least = UINT32_MAX, most = 0, total = 0;
		uint64_t accesses = 0, misses = 0;
		uint64_t data_accesses = 0, data_flash_misses = 0, data_ram_misses = 0;
	} parts[] = {{"detect", &benchmark::Cycle::detect_us,
				  &benchmark::Cycle::detect_cache},
				 {"altitude band", &benchmark::Cycle::altitude_us,
				  &benchmark::Cycle::altitude_cache},
				 {"track band", &benchmark::Cycle::track_us,
				  &benchmark::Cycle::track_cache},
				 {"speed band", &benchmark::Cycle::speed_us,
				  &benchmark::Cycle::speed_cache}};
	benchmark::Cycles cycles(kSkyAircraft, kCaches);
	benchmark::Cycle cycle;
	for (int i = 0; i < kCycles; i++) {
		vTaskDelay(1);
		cycle = cycles.measure_next_second();
		for (Stage& part : parts) {
			part.least = std::min(part.least, cycle.*part.us);
			part.most = std::max(part.most, cycle.*part.us);
			part.total += cycle.*part.us;
			if (part.cache) {
				part.accesses += (cycle.*part.cache).instruction_accesses;
				part.misses += (cycle.*part.cache).instruction_misses;
				part.data_accesses += (cycle.*part.cache).data_accesses;
				part.data_flash_misses += (cycle.*part.cache).data_flash_misses;
				part.data_ram_misses += (cycle.*part.cache).data_ram_misses;
			}
		}
	}
	output.print("%u aircraft, %u alerting, %u bands, ms\n",
				 (unsigned)kSkyAircraft, (unsigned)cycle.alerting_aircraft,
				 (unsigned)cycle.band_count);
	for (const Stage& part : parts) {
		output.print("%-14s least %6.1f  mean %6.1f  most %6.1f", part.name,
					 part.least / 1000.0, part.total / 1000.0 / kCycles,
					 part.most / 1000.0);
		if (kCaches != nullptr && part.cache) {
			output.print("  fetches %7.0f k  misses %6.0f  %.2f %%",
						 static_cast<double>(part.accesses) / 1000.0 / kCycles,
						 static_cast<double>(part.misses) / kCycles,
						 part.accesses
							 ? 100.0 * static_cast<double>(part.misses) /
								   static_cast<double>(part.accesses)
							 : 0);
			output.print(
				"\n%-14s data accesses %7.0f k  misses flash %6.0f  ram %6.0f",
				"", static_cast<double>(part.data_accesses) / 1000.0 / kCycles,
				static_cast<double>(part.data_flash_misses) / kCycles,
				static_cast<double>(part.data_ram_misses) / kCycles);
		}
		output.print("\n");
	}
	output.print(
		"heap lowest %u KB  stack left %u B\n",
		(unsigned)(heap_caps_get_minimum_free_size(MALLOC_CAP_DEFAULT) / 1024),
		(unsigned)uxTaskGetStackHighWaterMark(nullptr));
}

void cycle(Output& output) {
	benchmark::Cycles cycles(kSkyAircraft);
	for (int i = 1; i <= kCycles; i++) {
		vTaskDelay(1);
		const benchmark::Cycle took = cycles.measure_next_second();
		output.print(
			"cycle %d  detect %.1f  altitude %.1f  track %.1f"
			"  speed %.1f  total %.1f ms  aircraft %u  alerting %u  bands "
			"%u\n",
			i, took.detect_us / 1000.0, took.altitude_us / 1000.0,
			took.track_us / 1000.0, took.speed_us / 1000.0,
			took.total_us() / 1000.0, (unsigned)kSkyAircraft,
			(unsigned)took.alerting_aircraft, (unsigned)took.band_count);
	}
}
#endif

#ifdef HWTEST_RENDER
bool valid_render_mask(unsigned mask) {
	constexpr unsigned geometry =
		RENDER_STUDY_GEOMETRY | RENDER_STUDY_GEOMETRY_EXTREME;
	constexpr unsigned grid =
		RENDER_STUDY_GRID_CACHE | RENDER_STUDY_SPARSE_GRID;
	constexpr unsigned drawing =
		RENDER_STUDY_DRAW | RENDER_STUDY_DRAW_EXTREME | RENDER_STUDY_DRAW_FINE |
		RENDER_STUDY_DRAW_TEN | RENDER_STUDY_DRAW_TEN_BOUNDED;
	constexpr unsigned all = geometry | RENDER_STUDY_RECOVERY_VARIANTS |
							 drawing | RENDER_STUDY_INTERNAL_BUFFER |
							 RENDER_STUDY_INVALIDATION | grid |
							 RENDER_STUDY_GENERATIONS | RENDER_STUDY_TEXT_CACHE;
	if ((mask & ~all) || ((mask & RENDER_STUDY_RECOVERY_CROPPED_BANKS) &&
						  !(mask & RENDER_STUDY_RECOVERY_PREPARED_BATCH))) {
		return false;
	}
	const unsigned recovery = mask & RENDER_STUDY_RECOVERY_VARIANTS;
	constexpr unsigned prepared_crop = RENDER_STUDY_RECOVERY_PREPARED_BATCH |
									   RENDER_STUDY_RECOVERY_CROPPED_BANKS;
	return std::popcount(mask & geometry) <= 1 &&
		   std::popcount(mask & grid) <= 1 &&
		   std::popcount(mask & drawing) <= 1 &&
		   (std::popcount(recovery) <= 1 || recovery == prepared_crop);
}

void render_memory(Output& output, const char* phase) {
	multi_heap_info_t internal{};
	heap_caps_get_info(&internal, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
	output.print(
		"%s: internal free %u B, largest block %u B, low %u B, "
		"PSRAM free %u B, hwtest stack low %u B\n",
		phase, (unsigned)internal.total_free_bytes,
		(unsigned)internal.largest_free_block,
		(unsigned)internal.minimum_free_bytes,
		(unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT),
		(unsigned)uxTaskGetStackHighWaterMark(nullptr));
	if (lv_is_initialized()) {
		lv_mem_monitor_t heap{};
		lv_mem_monitor(&heap);
		output.print(
			"LVGL heap free %u B, largest block %u B, peak used %u B\n",
			(unsigned)heap.free_size, (unsigned)heap.free_biggest_size,
			(unsigned)heap.max_used);
	}
}

lv_display_t* render_panel(Output& output) {
	char sha256[65]{};
	const auto& digest = esp_app_get_description()->app_elf_sha256;
	for (size_t i = 0; i < sizeof digest; ++i) {
		(void)std::snprintf(sha256 + i * 2, 3, "%02x", digest[i]);
	}
	output.print(
#if CONFIG_IDF_TARGET_ESP32P4
		"Render image ELF %s PSRAM %u MHz L2 cache line %u B, L2 %u KiB\n",
		sha256, CONFIG_SPIRAM_SPEED, CONFIG_CACHE_L2_CACHE_LINE_SIZE,
		CONFIG_CACHE_L2_CACHE_SIZE / 1024U);
#else
		"Render image ELF %s PSRAM %u MHz cache line %u B, "
		"D-cache %u KiB\n",
		sha256, CONFIG_SPIRAM_SPEED, CONFIG_ESP32S3_DATA_CACHE_LINE_SIZE,
		CONFIG_ESP32S3_DATA_CACHE_SIZE / 1024U);
	char sha256[65]{};
	const auto& digest = esp_app_get_description()->app_elf_sha256;
	for (size_t i = 0; i < sizeof digest; ++i) {
		(void)std::snprintf(sha256 + i * 2, 3, "%02x", digest[i]);
	}
	output.print(
#if CONFIG_IDF_TARGET_ESP32P4
		"Render image ELF %s PSRAM %u MHz L2 cache line %u B, L2 %u KiB\n",
		sha256, CONFIG_SPIRAM_SPEED, CONFIG_CACHE_L2_CACHE_LINE_SIZE,
		CONFIG_CACHE_L2_CACHE_SIZE / 1024U);
#else
		"Render image ELF %s PSRAM %u MHz cache line %u B, "
		"D-cache %u KiB\n",
		sha256, CONFIG_SPIRAM_SPEED, CONFIG_ESP32S3_DATA_CACHE_LINE_SIZE,
		CONFIG_ESP32S3_DATA_CACHE_SIZE / 1024U);
#endif
	render_memory(output, "Before render setup");
	static lv_display_t* panel = nullptr;
	if (panel) {
		return panel;
	}
	constexpr size_t bytes =
		display::WIDTH * display::HEIGHT * sizeof(uint16_t);
	void* pixels = heap_caps_aligned_alloc(LV_DRAW_BUF_ALIGN, bytes,
										   MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
	if (!pixels) {
		return nullptr;
	}
	lv_init();
	lv_tick_set_cb(
		[] { return static_cast<uint32_t>(esp_timer_get_time() / 1000); });
	panel = lv_display_create(display::WIDTH, display::HEIGHT);
	if (!panel) {
		heap_caps_free(pixels);
		return nullptr;
	}
	lv_display_set_color_format(panel, LV_COLOR_FORMAT_RGB565);
	lv_display_set_buffers(panel, pixels, nullptr, bytes,
						   LV_DISPLAY_RENDER_MODE_DIRECT);
	lv_display_set_flush_cb(
		panel, [](lv_display_t* display, const lv_area_t*, uint8_t*) {
			lv_display_flush_ready(display);
		});
	render_memory(output, "Before UI creation");
	display::create(panel, {});
	render_memory(output, "After UI creation");
	return panel;
}

void render_periodic(Output& output, unsigned mask, bool scenarios) {
	const char* test = scenarios ? "render_scenarios" : "render_periodic";
	if (!valid_render_mask(mask) ||
		(scenarios && (mask & RENDER_STUDY_INTERNAL_BUFFER))) {
		output.report(test, false, "unknown or conflicting render variant");
		return;
	}
	if (lv_display_t* panel = render_panel(output)) {
		const render::StudyBuffer buffer(panel, mask);
		if (!buffer.valid()) {
			output.report(test, false, "draw buffer allocation failed");
			return;
		}
		const unsigned previous = airgrep_render_study_flags;
		airgrep_render_study_flags = mask;
		output.print("Render study mask %u\n", mask);
		(scenarios ? render::scenarios : render::periodic)(
			output, panel, [] { vTaskDelay(1); });
		render_memory(output, "After periodic run");
		airgrep_render_study_flags = previous;
	} else {
		output.report(test, false, "panel allocation failed");
	}
}

void render_single(Output& output) {
	if (lv_display_t* panel = render_panel(output)) {
		render::single(output, panel);
		render_memory(output, "After single render");
	} else {
		output.report("render_single", false, "panel allocation failed");
	}
}

void render_profile(Output& output) {
	if (lv_display_t* panel = render_panel(output)) {
		render::profile(output, panel, [] { vTaskDelay(1); });
	} else {
		output.report("render_profile", false, "panel allocation failed");
	}
}

void render_study(Output& output, std::optional<unsigned> mask,
				  bool focused = false) {
	const char* name = focused ? "render_focus" : "render_study";
	if (mask && !valid_render_mask(*mask)) {
		output.report(name, false, "unknown or conflicting render variant");
		return;
	}
	if (lv_display_t* panel = render_panel(output)) {
		render::study(
			output, panel, [] { vTaskDelay(1); }, render_memory, mask, focused);
	} else {
		output.report(name, false, "panel allocation failed");
	}
}

void render_accuracy(Output& output, unsigned mask) {
	if (!valid_render_mask(mask)) {
		output.report("render_accuracy", false,
					  "unknown or conflicting render variant");
		return;
	}
	if (lv_display_t* panel = render_panel(output)) {
		render::accuracy(output, panel, [] { vTaskDelay(1); }, mask);
		render_memory(output, "After accuracy run");
	} else {
		output.report("render_accuracy", false, "panel allocation failed");
	}
}

void render_publications(Output& output, unsigned mask) {
	if (!valid_render_mask(mask) || (mask & RENDER_STUDY_INTERNAL_BUFFER)) {
		output.report("render_publications", false,
					  "requires a valid direct-buffer mask");
		return;
	}
	if (lv_display_t* panel = render_panel(output)) {
		render::publications(output, panel, [] { vTaskDelay(1); }, mask);
	} else {
		output.report("render_publications", false, "panel allocation failed");
	}
}

void render_atlas(Output& output, unsigned mask) {
	if (!valid_render_mask(mask) || (mask & RENDER_STUDY_INTERNAL_BUFFER)) {
		output.report("render_atlas", false,
					  "requires a valid direct-buffer mask");
		return;
	}
	if (lv_display_t* panel = render_panel(output)) {
		render::atlas(output, panel, [] { vTaskDelay(1); }, mask);
		render_memory(output, "After symbol study");
	} else {
		output.report("render_atlas", false, "panel allocation failed");
	}
}

void render_recovery(Output& output, unsigned mask) {
	if (!valid_render_mask(mask) || (mask & RENDER_STUDY_INTERNAL_BUFFER)) {
		output.report("render_recovery", false,
					  "requires a valid direct-buffer mask");
		return;
	}
	if (lv_display_t* panel = render_panel(output)) {
		render::recovery(output, panel, [] { vTaskDelay(1); }, mask);
	} else {
		output.report("render_recovery", false, "panel allocation failed");
	}
}
#endif

constexpr Entry kEntries[] = {
#if CONFIG_AIRGREP_BOARD_PLUS
	{"charger_identity", "The charger names itself", false, charger_identity},
	{"battery_identity", "The fuel gauge names itself", false,
	 battery_identity},
	{"barometer_identity", "The barometer names itself", false,
	 barometer_identity},
	{"fusb_identity", "The USB-C controller names itself", false,
	 fusb_identity},
	{"expander_identity", "The port expander answers", false,
	 expander_identity},
	{"drivers_ready", "Every driver is ready", false, drivers_ready},
#endif
#ifdef HWTEST_BENCHMARKS
	{"alerting_10", "DAIDALUS alerting only, 10 aircraft", true, engine<10>},
	{"alerting_50", "DAIDALUS alerting only, 50 aircraft", true, engine<50>},
	{"alerting_100", "DAIDALUS alerting only, 100 aircraft", true, engine<100>},
	{"alerting_200", "DAIDALUS alerting only, 200 aircraft", true, engine<200>},
	{"alerting_400", "DAIDALUS alerting only, 400 aircraft", true, engine<400>},
	{"stages",
	 "Detection and guidance bands, per-stage timings for 200 aircraft", true,
	 stages},
	{"cycle", "Five detection and guidance cycles with 200 aircraft", true,
	 cycle},
#endif
#ifdef HWTEST_RENDER
#if CONFIG_AIRGREP_BOARD_P4_NANO
	{"render_comparison",
	 "Measure the ten S3 baseline scenes and emit RGB565 frames", true,
	 [](Output& output) {
		 if (auto* panel = render_panel(output)) {
			 render::comparison(output, panel);
		 } else {
			 output.report("render_comparison", false,
						   "panel allocation failed");
		 }
	 }},
#endif
	{"render_periodic", "Time periodic LVGL rendering, optional study mask",
	 true,
	 [](Output& output) {
		 render_periodic(output, RENDER_STUDY_DEFAULT, false);
	 },
	 [](Output& output, unsigned mask) {
		 render_periodic(output, mask, false);
	 }},
	{"render_single",
	 "Render one full traffic frame with the LVGL timer stopped", true,
	 render_single},
	{"render_profile", "Profile full traffic frames with LVGL draw hooks", true,
	 render_profile},
	{"render_study", "Compare render variants, optional decimal mask", true,
	 [](Output& output) { render_study(output, {}); },
	 [](Output& output, unsigned mask) { render_study(output, mask); }},
	{"render_focus", "Measure a single mask over six representative redraws",
	 true,
	 [](Output& output) { render_study(output, RENDER_STUDY_DEFAULT, true); },
	 [](Output& output, unsigned mask) { render_study(output, mask, true); }},
	{"render_accuracy", "Compare native RGB565 frames, optional decimal mask",
	 true,
	 [](Output& output) { render_accuracy(output, RENDER_STUDY_DEFAULT); },
	 render_accuracy},
	{"render_publications",
	 "Count whole-radar draws for status, traffic, GNSS and bands", true,
	 [](Output& output) { render_publications(output, RENDER_STUDY_DEFAULT); },
	 render_publications},
	{"render_atlas", "Measure cold and warm aircraft symbol rotations", true,
	 [](Output& output) { render_atlas(output, RENDER_STUDY_DEFAULT); },
	 render_atlas},
	{"render_scenarios",
	 "Time quiet, little traffic, warning and recovery; check redraws and zoom",
	 true,
	 [](Output& output) {
		 render_periodic(output, RENDER_STUDY_DEFAULT, true);
	 },
	 [](Output& output, unsigned mask) {
		 render_periodic(output, mask, true);
	 }},
	{"render_recovery",
	 "Measure paired recovery outline costs across sector sizes", true,
	 [](Output& output) { render_recovery(output, RENDER_STUDY_DEFAULT); },
	 render_recovery},
#endif
};

std::atomic_flag running = ATOMIC_FLAG_INIT;

struct Run {
	Run(const Entry& entry, Output output, SemaphoreHandle_t done,
		std::optional<unsigned> mask)
		: entry(entry), output(output), done(done), mask(mask) {}

	const Entry& entry;
	Output output;
	SemaphoreHandle_t done;
	std::optional<unsigned> mask;
};

void run_task(void* arg) {
	auto& run = *static_cast<Run*>(arg);
	if (run.mask && run.entry.run_with_mask) {
		run.entry.run_with_mask(run.output, *run.mask);
	} else {
		run.entry.run(run.output);
	}
	xSemaphoreGive(run.done);
	vTaskDelete(nullptr);
}
}

std::span<const Entry> entries() { return kEntries; }

RunResult run(const Entry& entry, std::FILE* stream,
			  std::optional<unsigned> mask) {
	if (running.test_and_set()) {
		return RunResult::busy;
	}
	StaticSemaphore_t storage;
	Run request{entry, Output(stream), xSemaphoreCreateBinaryStatic(&storage),
				mask};
	// Below everything that keeps the device working, and on one core, so a
	// run knows which idle task it keeps waiting.
	auto created =
		xTaskCreatePinnedToCore(run_task, "hwtest", kStackBytes, &request,
								tskIDLE_PRIORITY + 1, nullptr, 1);
	if (created == pdPASS) {
		xSemaphoreTake(request.done, portMAX_DELAY);
	} else {
		request.output.print(
			"hwtest needs a %u B stack, largest internal block %u B\n",
			(unsigned)kStackBytes,
			(unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL |
													   MALLOC_CAP_8BIT));
	}
	vSemaphoreDelete(request.done);
	running.clear();
	return created == pdPASS ? RunResult::done : RunResult::no_memory;
}

void run_boot_checks() {
#if CONFIG_AIRGREP_BOARD_PLUS
	Output output(stdout);
	for (const Entry& entry : kEntries) {
		if (entry.benchmark) {
			continue;
		}
		if (entry.run == drivers_ready) {
			report_driver_readiness(output,
									esp_timer_get_time() + kReadyTimeoutUs);
		} else {
			entry.run(output);
		}
	}
#endif
}
}
