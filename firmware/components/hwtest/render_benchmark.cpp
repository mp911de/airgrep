#include "render_benchmark.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <utility>

#include "display/display.hpp"
#include "render_profile.hpp"

#if CONFIG_AIRGREP_BOARD_P4_NANO
#include "esp_app_desc.h"
#include "esp_pm.h"
#include "esp_private/esp_clk.h"
#include "esp_rom_crc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "scenes.hpp"
#endif

#ifdef HWTEST_RENDER
#include "display/render_study.h"
#include "radar_outline.h"
#include "radar_recovery_study.h"
#include "render_buffer_study.hpp"
#include "render_recovery_fixture.hpp"
namespace {
bool omit_text_outlines;
}

extern "C" void __real_radar_outline_text(lv_layer_t*, const char*,
										  const lv_font_t*, lv_color_t,
										  const lv_area_t*);
extern "C" void __wrap_radar_outline_text(lv_layer_t* layer, const char* text,
										  const lv_font_t* font,
										  lv_color_t color,
										  const lv_area_t* area) {
	if (!omit_text_outlines) {
		__real_radar_outline_text(layer, text, font, color, area);
	}
}
#endif

namespace hwtest::render {
namespace {
using Clock = std::chrono::steady_clock;
using Microseconds = std::chrono::microseconds;
using Milliseconds = std::chrono::duration<double, std::milli>;
constexpr size_t kFrames = 20;
enum class Scene {
	quiet,
	traffic,
	recovery,
	moving_band,
	one_target,
	three_targets,
	warning
};

struct Publication {
	display::RadarGenerations generations;
	unsigned status{}, moved{}, rotated{}, band{};
	std::span<const conflicts::Band> track_bands{};
};

void update(Scene scene, unsigned step, bool history = true,
			const Publication* publication = nullptr, uint8_t range_nm = 4,
			bool beyond_divider = false) {
	static display::RadarGenerations fixture_versions;
	static std::optional<Scene> prior_scene;
	static unsigned prior_step{};
	static bool prior_history{};
	display::ViewState model;
	model.radar_range_nm = range_nm;
	model.hour = 12;
	model.minute = static_cast<uint8_t>(step % 60);
	model.fix = display::Fix::fix_3d;
	model.satellites = 12;
	model.battery = display::Battery::discharging;
	model.battery_percent = 80;
	if (publication) {
		prior_scene.reset();
		model.radar_generations = publication->generations;
		model.minute = static_cast<uint8_t>(publication->status % 60);
		model.battery_percent =
			static_cast<uint8_t>(80 + publication->status % 2);
	} else {
		if (!prior_scene) {
			fixture_versions.resync = true;
		}
		if (prior_scene != scene || prior_history != history ||
			(scene != Scene::quiet && prior_step != step)) {
			fixture_versions.bump(fixture_versions.traffic);
		}
		if (prior_scene != scene ||
			(scene == Scene::moving_band && prior_step != step)) {
			fixture_versions.bump(fixture_versions.daidalus);
		}
		model.radar_generations = fixture_versions;
		prior_scene = scene;
		prior_step = step;
		prior_history = history;
	}
	model.wifi_network = "";
	model.wifi_password = "";
	std::array<display::Target, 12> targets{};
	if (scene != Scene::quiet) {
		const bool sparse =
			scene == Scene::one_target || scene == Scene::three_targets;
		const size_t count =
			sparse ? (scene == Scene::one_target ? 1u : 3u) : targets.size();
		for (unsigned i = 0; i < count; ++i) {
			auto& target = targets[i];
			target.address = 0xa00001 + i;
			(void)std::snprintf(target.callsign, sizeof target.callsign,
								"TEST%02u", i);
			target.kind = display::Kind::light;
			target.radar_position = display::RadarPosition::inside_ring;
			target.bearing_deg = static_cast<uint16_t>(
				(30 * i + (sparse ? 10 * step : step)) % 360);
			if (publication) {
				target.bearing_deg = static_cast<uint16_t>(
					(target.bearing_deg + publication->rotated +
					 (i == 0 ? publication->moved : 0)) %
					360);
			}
			target.track_deg = (target.bearing_deg + 90) % 360;
			target.track_valid = true;
			target.distance_nm = 1.0f + 0.2f * static_cast<float>(i);
			target.relative_altitude_ft = static_cast<int16_t>(100 * i);
			if (sparse) {
				target.distance_nm = 0.8f + static_cast<float>(i) * 0.4f +
									 static_cast<float>(step) * 0.025f;
				target.predicted = true;
				target.speed_kt = 90;
				target.turn_dps = 3;
			}
			if (beyond_divider && i > 0) {
				target.radar_position = display::RadarPosition::beyond_ring;
				target.distance_nm += static_cast<float>(range_nm);
			}
			if (scene == Scene::moving_band) {
				target.distance_nm += 0.13f * static_cast<float>(step);
				target.relative_altitude_ft =
					static_cast<int16_t>(100 * (i + step));
				target.level = conflicts::Level::advisory;
				target.conflict_in_s = static_cast<uint16_t>(45 + i - step);
			}
			if (scene == Scene::warning && i == 0) {
				target.level = conflicts::Level::alert;
				target.conflict_in_s = static_cast<uint16_t>(30 - step % 30);
				target.distance_nm =
					0.9f - 0.01f * static_cast<float>(step % 30);
				target.relative_altitude_ft = 200;
				model.alert = true;
			}
			const float angle = static_cast<float>(target.bearing_deg) *
								std::numbers::pi_v<float> / 180;
			const float right = std::sin(angle), ahead = std::cos(angle);
			target.tail_count = display::kTailSamples;
			for (size_t j = 0; j < display::kTailSamples; ++j) {
				const float behind = 0.02f * static_cast<float>(j + 1);
				target.tail[j] = {target.distance_nm * right - behind * ahead,
								  target.distance_nm * ahead + behind * right};
				if (sparse) {
					const float bend = behind * behind * 0.35f;
					target.tail[j].right_nm -= bend * right;
					target.tail[j].ahead_nm -= bend * ahead;
				}
			}
		}
		model.traffic = std::span(targets).first(count);
		model.traffic_inside = beyond_divider ? 1 : count;
		model.track_history = history;
	}
	conflicts::Band bands[] = {{0, 360, conflicts::BandRegion::recovery}};
	constexpr conflicts::Band track_warning[] = {
		{0, 65, conflicts::BandRegion::warning},
		{315, 360, conflicts::BandRegion::warning}};
	constexpr conflicts::Band altitude_warning[] = {
		{-500, 400, conflicts::BandRegion::warning}};
	constexpr conflicts::Band speed_warning[] = {
		{-12, 15, conflicts::BandRegion::warning}};
	if (scene == Scene::recovery || scene == Scene::moving_band) {
		if (publication) {
			bands[0].from = static_cast<float>(publication->band);
		}
		if (scene == Scene::moving_band) {
			bands[0].from = static_cast<float>(step * 3);
			bands[0].to = bands[0].from + 180;
		}
		model.conflict_indicator = true;
		model.track_bands = bands;
		if (publication && !publication->track_bands.empty()) {
			model.track_bands = publication->track_bands;
		}
	}
	if (scene == Scene::warning) {
		model.conflict_indicator = true;
		model.track_bands = track_warning;
		model.altitude_bands = altitude_warning;
		model.speed_bands = speed_warning;
	}
	display::update(model);
	fixture_versions.acknowledge();
}

// A refresh timer may run with no invalidated area. Only a completed draw
// counts.
struct Measurement {
	Clock::time_point start{};
	Microseconds last{};
	unsigned frames = 0;
	DrawProfile* profile{};

	static void event(lv_event_t* event) {
		auto& sample =
			*static_cast<Measurement*>(lv_event_get_user_data(event));
		if (lv_event_get_code(event) == LV_EVENT_RENDER_START) {
			sample.start = Clock::now();
			if (sample.profile) {
				sample.profile->start();
			}
		} else {
			if (sample.profile) {
				DrawProfile::stop();
			}
			sample.last = std::chrono::duration_cast<Microseconds>(
				Clock::now() - sample.start);
			++sample.frames;
		}
	}
};

class Run {
   public:
	Run(lv_display_t* panel, Measurement& sample)
		: panel_(panel), sample_(sample) {
		lv_display_add_event_cb(panel, Measurement::event,
								LV_EVENT_RENDER_START, &sample);
		lv_display_add_event_cb(panel, Measurement::event,
								LV_EVENT_RENDER_READY, &sample);
	}
	~Run() {
		lv_timer_pause(lv_display_get_refr_timer(panel_));
		lv_display_remove_event_cb_with_user_data(panel_, Measurement::event,
												  &sample_);
	}
	Run(const Run&) = delete;
	Run& operator=(const Run&) = delete;
	Run(Run&&) = delete;
	Run& operator=(Run&&) = delete;

   private:
	lv_display_t* panel_;
	Measurement& sample_;
};

bool measure(Output& output, lv_display_t* panel, Measurement& sample,
			 Scene scene, const char* name, bool full,
			 void (*wait_one_tick)()) {
	std::array<Microseconds, kFrames> times{};
	Clock::time_point began{};
	Clock::duration update_time{}, wait_time{}, draw_time{};
	for (unsigned step = 0; step <= kFrames; ++step) {
		const auto update_start = Clock::now();
		update(scene, step);
		const auto updated = Clock::now();
		if (full || step == 0) {
			lv_obj_invalidate(lv_display_get_screen_active(panel));
		}
		const unsigned before = sample.frames;
		const auto deadline = Clock::now() + std::chrono::seconds(5);
		Clock::duration waited{};
		do {
			const auto wait_start = Clock::now();
			wait_one_tick();
			waited += Clock::now() - wait_start;
			lv_timer_handler();
		} while (sample.frames == before && Clock::now() < deadline);
		if (sample.frames != before + 1) {
			output.print("%s %s step %u completed %u renders\n", name,
						 full ? "full" : "dirty", step, sample.frames - before);
			return false;
		}
		if (step == 0) {
			began = Clock::now();
		} else {
			times[step - 1] = sample.last;
			update_time += updated - update_start;
			wait_time += waited;
			draw_time += sample.last;
		}
	}
	const std::chrono::duration<double> elapsed = Clock::now() - began;
	const auto mean_ms = [](auto duration) {
		return Milliseconds(duration).count() / kFrames;
	};
	std::ranges::sort(times);
	output.print(
		"%s %s  %u renders  %.2f renders/s  draw p95 %.2f ms\n", name,
		full ? "full" : "dirty", (unsigned)kFrames, kFrames / elapsed.count(),
		static_cast<double>(times[(95 * kFrames + 99) / 100 - 1].count()) /
			1000.0);
	output.print(
		"  mean ms/frame  update %.2f  tick wait %.2f  draw %.2f  other %.2f  "
		"total %.2f\n",
		mean_ms(update_time), mean_ms(wait_time), mean_ms(draw_time),
		mean_ms(elapsed - update_time - wait_time - draw_time),
		mean_ms(elapsed));
	return true;
}

void full_frame(lv_display_t* panel) {
	lv_obj_invalidate(lv_display_get_screen_active(panel));
	lv_timer_t* timer = lv_display_get_refr_timer(panel);
	lv_timer_pause(timer);
	lv_display_refr_timer(timer);
}

#ifdef HWTEST_RENDER
bool measure_text_outlines(Output& output, lv_display_t* panel,
						   Measurement& sample, void (*wait_one_tick)()) {
	constexpr unsigned pairs = 6;
	const unsigned before = sample.frames;
	Microseconds enabled{}, disabled{};
	std::array<Microseconds, pairs> deltas{};
	for (unsigned i = 0; i < pairs; ++i) {
		Microseconds on{}, off{};
		for (unsigned j = 0; j < 2; ++j) {
			wait_one_tick();
			omit_text_outlines = (i + j) % 2 == 0;
			full_frame(panel);
			(omit_text_outlines ? off : on) = sample.last;
		}
		enabled += on;
		disabled += off;
		deltas[i] = on - off;
	}
	omit_text_outlines = false;
	full_frame(panel);
	std::ranges::sort(deltas);
	output.print(
		"  text outlines (%u pairs)  mean on %.2f ms  off %.2f ms  median "
		"paired cost %+.2f ms\n",
		pairs, Milliseconds(enabled).count() / pairs,
		Milliseconds(disabled).count() / pairs,
		Milliseconds(deltas[pairs / 2 - 1] + deltas[pairs / 2]).count() / 2);
	return sample.frames == before + pairs * 2 + 1;
}

bool study_row(Output& output, lv_display_t* panel, Measurement& sample,
			   const StudyBuffer& buffer, unsigned pass, Scene scene,
			   const char* name, bool full, void (*wait_one_tick)()) {
	constexpr unsigned frames = 8;
	std::array<Microseconds, frames> total{};
	std::chrono::microseconds update_time{}, draw_time{}, total_time{};
	lv_timer_t* timer = lv_display_get_refr_timer(panel);
	for (unsigned step = 0; step <= frames; ++step) {
		wait_one_tick();
		const unsigned before = sample.frames;
		const auto start = Clock::now();
		update(scene, step);
		const auto updated = Clock::now();
		if (full || step == 0) {
			lv_obj_invalidate(lv_display_get_screen_active(panel));
		}
		lv_display_refr_timer(timer);
		const auto ready = Clock::now();
		if (sample.frames != before + 1) {
			output.print("mask %u %s step %u completed %u renders\n",
						 airgrep_render_study_flags, name, step,
						 sample.frames - before);
			return false;
		}
		if (step != 0) {
			update_time +=
				std::chrono::duration_cast<Microseconds>(updated - start);
			draw_time += sample.last;
			total[step - 1] =
				std::chrono::duration_cast<Microseconds>(ready - start);
			total_time += total[step - 1];
		} else {
			output.print(
				"warmup %u %u %s %s update %.2f draw %.2f total %.2f ms\n",
				pass, airgrep_render_study_flags, name, full ? "full" : "dirty",
				Milliseconds(updated - start).count(),
				Milliseconds(sample.last).count(),
				Milliseconds(ready - start).count());
		}
	}
	std::ranges::sort(total);
	output.print("study %u %u %s %s %u %.2f %.2f %.2f %.2f %.2f %08lx\n", pass,
				 airgrep_render_study_flags, name, full ? "full" : "dirty",
				 frames, Milliseconds(update_time).count() / frames,
				 Milliseconds(draw_time).count() / frames,
				 Milliseconds(total_time).count() / frames,
				 Milliseconds(total.front()).count(),
				 Milliseconds(total.back()).count(),
				 static_cast<unsigned long>(buffer.checksum()));
	return true;
}
#endif
}

#ifdef HWTEST_RENDER
void publications(Output& output, lv_display_t* panel, void (*wait_one_tick)(),
				  unsigned mask) {
	const unsigned previous = airgrep_render_study_flags;
	airgrep_render_study_flags = mask;
	const StudyBuffer buffer(panel, mask);
	Measurement sample;
	const Run run(panel, sample);
	update(Scene::quiet, 0);
	full_frame(panel);
	auto* radar =
		lv_obj_find_by_name(lv_display_get_screen_active(panel), "radar");
	if (!radar) {
		airgrep_render_study_flags = previous;
		output.report("render_publications", false, "radar widget unavailable");
		return;
	}
	unsigned draws{};
	const auto count_draw = [](lv_event_t* event) {
		++*static_cast<unsigned*>(lv_event_get_user_data(event));
	};
	lv_obj_add_event_cb(radar, count_draw, LV_EVENT_DRAW_MAIN, &draws);
	bool ok = true;
	constexpr unsigned publications = 8;
	enum class Domain { status, traffic, gnss, daidalus, wrap };
	for (unsigned pass = 1; pass <= 2; ++pass) {
		Publication frame{};
		frame.generations.resync = true;
		update(Scene::quiet, 0);
		wait_one_tick();
		full_frame(panel);
		update(Scene::recovery, 0, true, &frame);
		frame.generations.acknowledge();
		wait_one_tick();
		full_frame(panel);
		for (const auto& [domain, name] : {std::pair{Domain::status, "status"},
										   {Domain::traffic, "traffic"},
										   {Domain::gnss, "gnss"},
										   {Domain::daidalus, "daidalus"},
										   {Domain::wrap, "wrap"}}) {
			unsigned drawn_frames = 0;
			const unsigned initial = draws;
			const unsigned first = sample.frames;
			Clock::duration update_time{}, total_time{};
			for (unsigned step = 0; step < publications; ++step) {
				++frame.status;
				switch (domain) {
					case Domain::traffic:
						frame.generations.bump(frame.generations.traffic);
						frame.moved += 3;
						break;
					case Domain::gnss:
						frame.generations.bump(frame.generations.gnss);
						frame.rotated += 3;
						break;
					case Domain::daidalus:
						frame.generations.bump(frame.generations.daidalus);
						frame.band += 3;
						break;
					case Domain::wrap:
						for (unsigned i = 0; i < 256; ++i) {
							frame.generations.bump(frame.generations.traffic);
						}
						frame.moved += 3;
						break;
					case Domain::status:
						break;
				}
				wait_one_tick();
				const unsigned before = draws;
				const auto start = Clock::now();
				update(Scene::recovery, 0, true, &frame);
				frame.generations.acknowledge();
				const auto updated = Clock::now();
				lv_display_refr_timer(lv_display_get_refr_timer(panel));
				total_time += Clock::now() - start;
				update_time += updated - start;
				drawn_frames += draws != before;
			}
			const unsigned renders = sample.frames - first;
			const unsigned calls = draws - initial;
			const uint32_t dirty = buffer.checksum();
			wait_one_tick();
			full_frame(panel);
			const uint32_t full = buffer.checksum();
			output.print(
				"publication %u %u %s updates %u renders %u radar_frames %u "
				"radar_calls %u update_ms %.2f total_ms %.2f crc %08lx full "
				"%08lx\n",
				pass, mask, name, publications, renders, drawn_frames, calls,
				Milliseconds(update_time).count() / publications,
				Milliseconds(total_time).count() / publications,
				static_cast<unsigned long>(dirty),
				static_cast<unsigned long>(full));
			const bool expected =
				domain == Domain::status
					? (!(mask & RENDER_STUDY_GENERATIONS) || drawn_frames == 0)
					: drawn_frames == publications;
			ok = ok && expected && renders == publications && dirty == full;
		}
	}
	lv_obj_remove_event_cb_with_user_data(radar, count_draw, &draws);
	airgrep_render_study_flags = previous;
	wait_one_tick();
	update(Scene::traffic, 0);
	full_frame(panel);
	output.report(
		"render_publications", ok,
		ok ? "matched full refreshes" : "unexpected redraw or pixels");
}
#endif

void periodic(Output& output, lv_display_t* panel, void (*wait_one_tick)()) {
	Measurement sample;
	const Run run(panel, sample);
	for (const auto& [scene, name] : {std::pair{Scene::quiet, "quiet"},
									  {Scene::traffic, "traffic"},
									  {Scene::recovery, "recovery"}}) {
		for (const bool full : {false, true}) {
			if (!measure(output, panel, sample, scene, name, full,
						 wait_one_tick)) {
				output.report("render_periodic", false,
							  "unexpected render count");
				return;
			}
		}
	}
	output.report("render_periodic", true, "120 measured renders");
}

#if CONFIG_AIRGREP_BOARD_P4_NANO
#include "board_study.inc"

void comparison(Output& output, lv_display_t* panel) {
	output.report("render_comparison", final_frames(output, panel),
				  "final comparison");
}
#endif

void single(Output& output, lv_display_t* panel) {
	Measurement sample;
	const Run run(panel, sample);
	update(Scene::traffic, 0);
	full_frame(panel);
	output.print("traffic full  %u renders  draw %.2f ms\n", sample.frames,
				 static_cast<double>(sample.last.count()) / 1000.0);
	output.report("render_single", sample.frames == 1, "manual refresh");
}

void profile(Output& output, lv_display_t* panel, void (*wait_one_tick)()) {
	static_assert(LV_USE_OS == LV_OS_NONE,
				  "Draw hooks and refresh must run on the same task");
	Measurement sample;
	const Run run(panel, sample);
	struct Case {
		const char* name;
		Scene scene;
		bool history;
	};
	for (const auto& test :
		 {Case{"traffic", Scene::traffic, true},
		  Case{"traffic without history", Scene::traffic, false},
		  Case{"recovery", Scene::recovery, true}}) {
		wait_one_tick();
		update(test.scene, 0, test.history);
		const auto before = sample.frames;
		full_frame(panel);
		full_frame(panel);
		const auto baseline = sample.last;
		DrawProfile profile;
		sample.profile = &profile;
		full_frame(panel);
		DrawProfile::stop();
		sample.profile = nullptr;
		output.print(
			"%s full  baseline %.2f ms  profiled %.2f ms  delta %+.2f ms\n",
			test.name, Milliseconds(baseline).count(),
			Milliseconds(sample.last).count(),
			Milliseconds(sample.last - baseline).count());
		if (sample.frames != before + 3 ||
			!profile.print(output, sample.last)) {
			output.report("render_profile", false,
						  "incomplete frame or draw profile");
			return;
		}
#ifdef HWTEST_RENDER
		if (!measure_text_outlines(output, panel, sample, wait_one_tick)) {
			output.report("render_profile", false,
						  "incomplete text outline comparison");
			return;
		}
#endif
	}
	output.report("render_profile", true,
				  "three matched full-frame comparisons");
}

#ifdef HWTEST_RENDER
namespace {
struct Redraw {
	unsigned areas{}, pixels{}, radar_draws{};
	lv_area_t bounds{display::WIDTH, display::HEIGHT, -1, -1};

	static void flushed(lv_event_t* event) {
		auto& result = *static_cast<Redraw*>(lv_event_get_user_data(event));
		const auto& area =
			*static_cast<const lv_area_t*>(lv_event_get_param(event));
		++result.areas;
		result.pixels += lv_area_get_size(&area);
		result.bounds.x1 = std::min(result.bounds.x1, area.x1);
		result.bounds.y1 = std::min(result.bounds.y1, area.y1);
		result.bounds.x2 = std::max(result.bounds.x2, area.x2);
		result.bounds.y2 = std::max(result.bounds.y2, area.y2);
	}
	static void radar(lv_event_t* event) {
		++static_cast<Redraw*>(lv_event_get_user_data(event))->radar_draws;
	}
};
}

void scenarios(Output& output, lv_display_t* panel, void (*wait_one_tick)()) {
	Measurement sample;
	const Run run(panel, sample);
	auto* timer = lv_display_get_refr_timer(panel);
	update(Scene::quiet, 0);
	full_frame(panel);
	auto* radar =
		lv_obj_find_by_name(lv_display_get_screen_active(panel), "radar");
	if (!radar) {
		output.report("render_scenarios", false, "radar widget unavailable");
		return;
	}
	const StudyBuffer direct(panel, 0);
	bool ok = true;
	for (const auto& [scene, name] : {std::pair{Scene::quiet, "quiet"},
									  {Scene::one_target, "one_target"},
									  {Scene::three_targets, "three_targets"},
									  {Scene::traffic, "traffic"},
									  {Scene::warning, "warning"},
									  {Scene::recovery, "recovery"}}) {
		for (const bool full : {false, true}) {
			lv_timer_resume(timer);
			if (!measure(output, panel, sample, scene, name, full,
						 wait_one_tick)) {
				output.report("render_scenarios", false,
							  "unexpected render count");
				return;
			}
		}
		// Measure damage separately, after the timed sequence.
		Redraw damage;
		lv_display_add_event_cb(panel, Redraw::flushed, LV_EVENT_FLUSH_START,
								&damage);
		lv_obj_add_event_cb(radar, Redraw::radar, LV_EVENT_DRAW_MAIN, &damage);
		wait_one_tick();
		update(scene, kFrames + 1);
		lv_display_refr_timer(timer);
		lv_display_remove_event_cb_with_user_data(panel, Redraw::flushed,
												  &damage);
		lv_obj_remove_event_cb_with_user_data(radar, Redraw::radar, &damage);
		const uint32_t dirty = direct.checksum();
		wait_one_tick();
		full_frame(panel);
		const uint32_t full = direct.checksum();
		output.print(
			"damage %s areas %u pixels %u bounds %ld %ld %ld %ld radar_draws "
			"%u crc %08lx full %08lx\n",
			name, damage.areas, damage.pixels,
			static_cast<long>(damage.bounds.x1),
			static_cast<long>(damage.bounds.y1),
			static_cast<long>(damage.bounds.x2),
			static_cast<long>(damage.bounds.y2), damage.radar_draws,
			static_cast<unsigned long>(dirty),
			static_cast<unsigned long>(full));
		ok &= damage.areas > 0 && dirty == full;
	}
	for (const uint8_t range : display::RANGES_NM) {
		wait_one_tick();
		const auto start = Clock::now();
		update(Scene::three_targets, 8, true, nullptr, range);
		full_frame(panel);
		const auto first = Clock::now() - start;
		const auto first_draw = sample.last;
		const uint32_t crc = direct.checksum();
		wait_one_tick();
		full_frame(panel);
		output.print(
			"zoom %u first_total_ms %.2f first_draw_ms %.2f warm_draw_ms %.2f "
			"crc %08lx\n",
			static_cast<unsigned>(range), Milliseconds(first).count(),
			Milliseconds(first_draw).count(), Milliseconds(sample.last).count(),
			static_cast<unsigned long>(crc));
		ok &= crc == direct.checksum();
	}
	update(Scene::three_targets, 9, true, nullptr, 4, true);
	wait_one_tick();
	full_frame(panel);
	update(Scene::quiet, 10);
	wait_one_tick();
	lv_display_refr_timer(timer);
	const uint32_t cleared = direct.checksum();
	wait_one_tick();
	full_frame(panel);
	const uint32_t expected = direct.checksum();
	output.print("clear divider dirty %08lx full %08lx\n",
				 static_cast<unsigned long>(cleared),
				 static_cast<unsigned long>(expected));
	ok &= cleared == expected;
	update(Scene::traffic, 0);
	wait_one_tick();
	full_frame(panel);
	output.report("render_scenarios", ok,
				  ok ? "240 periodic renders and matched redraws"
					 : "inconsistent redraw");
}

void study(Output& output, lv_display_t* panel, void (*wait_one_tick)(),
		   void (*memory)(Output&, const char*), std::optional<unsigned> mask,
		   bool focused) {
	constexpr std::array cases{
		0u,
		1u,
		2u,
		4u,
		8u,
		64u,
		128u,
		1024u,
		2048u,
		RENDER_STUDY_GENERATIONS | 1024u,
		8192u,
		16384u,
		static_cast<unsigned>(RENDER_STUDY_DRAW_TEN),
		static_cast<unsigned>(RENDER_STUDY_DRAW_TEN_BOUNDED),
		1u | 4u | 64u | 1024u,
		2u | 8u | 128u | 1024u,
		static_cast<unsigned>(RENDER_STUDY_DEFAULT)};
	const auto previous = airgrep_render_study_flags;
	Measurement sample;
	const Run run(panel, sample);
	lv_timer_pause(lv_display_get_refr_timer(panel));
	output.print(
		"study pass mask scene redraw frames mean_update_ms mean_draw_ms "
		"mean_total_ms min_total_ms max_total_ms crc32\n");
	bool ok = true;
	for (unsigned pass = 1; pass <= 2 && ok; ++pass) {
		const size_t count = mask ? 1 : cases.size();
		for (size_t i = 0; i < count && ok; ++i) {
			airgrep_render_study_flags =
				mask.value_or(cases[pass == 1 ? i : count - i - 1]);
			const StudyBuffer buffer(panel, airgrep_render_study_flags);
			if (!buffer.valid()) {
				output.print(
					"mask %u could not allocate the requested buffer\n",
					airgrep_render_study_flags);
				ok = false;
				break;
			}
			for (const auto& [scene, name] :
				 {std::pair{Scene::quiet, "quiet"},
				  {Scene::traffic, "traffic"},
				  {Scene::recovery, "recovery"},
				  {Scene::moving_band, "moving_band"},
				  {Scene::one_target, "one_target"},
				  {Scene::three_targets, "three_targets"}}) {
				if (!mask && (scene == Scene::one_target ||
							  scene == Scene::three_targets)) {
					continue;
				}
				for (const bool full : {false, true}) {
					const bool dense = scene == Scene::traffic ||
									   scene == Scene::recovery ||
									   scene == Scene::moving_band;
					if (focused && full != dense) {
						continue;
					}
					if (!study_row(output, panel, sample, buffer, pass, scene,
								   name, full, wait_one_tick)) {
						ok = false;
						break;
					}
				}
				if (!ok) {
					break;
				}
			}
			memory(output, "After study variant");
		}
	}
	airgrep_render_study_flags = previous;
	wait_one_tick();
	update(Scene::traffic, 0);
	full_frame(panel);
	output.report(focused ? "render_focus" : "render_study", ok,
				  ok ? "two matched sweeps" : "incomplete render");
}

namespace {
constexpr size_t kPixelCount =
	static_cast<size_t>(display::WIDTH) * display::HEIGHT;
constexpr size_t kFrameBytes = kPixelCount * sizeof(uint16_t);

bool capture_pixels(lv_display_t* panel, Measurement& sample, Scene scene,
					unsigned step, unsigned mask, bool full,
					void (*wait_one_tick)()) {
	airgrep_render_study_flags = mask;
	const StudyBuffer buffer(panel, mask, wait_one_tick);
	if (!buffer.valid()) {
		return false;
	}
	const unsigned before = sample.frames;
	wait_one_tick();
	update(scene, step - 1);
	full_frame(panel);
	wait_one_tick();
	update(scene, step);
	if (full) {
		lv_obj_invalidate(lv_display_get_screen_active(panel));
	}
	lv_display_refr_timer(lv_display_get_refr_timer(panel));
	return sample.frames == before + 2;
}

bool compare_pixels(Output& output, unsigned mask, const char* scene,
					unsigned step, const char* pair, const uint16_t* reference,
					const uint16_t* candidate) {
	unsigned changed = 0;
	std::array<unsigned, 3> peak{};
	const auto delta = [](unsigned a, unsigned b, unsigned limit) {
		a = (a * 255 + limit / 2) / limit;
		b = (b * 255 + limit / 2) / limit;
		return std::max(a, b) - std::min(a, b);
	};
	for (size_t i = 0; i < kPixelCount; ++i) {
		const unsigned a = reference[i], b = candidate[i];
		if (a != b) {
			++changed;
			peak[0] = std::max(peak[0], delta(a >> 11, b >> 11, 31));
			peak[1] =
				std::max(peak[1], delta((a >> 5) & 63, (b >> 5) & 63, 63));
			peak[2] = std::max(peak[2], delta(a & 31, b & 31, 31));
		}
	}
	const auto crc = [](const uint16_t* pixels) {
		return static_cast<unsigned long>(esp_rom_crc32_le(
			0, reinterpret_cast<const uint8_t*>(pixels), kFrameBytes));
	};
	output.print("accuracy %u %s %u %s %u %.6f %u %u %u %08lx %08lx\n", mask,
				 scene, step, pair, changed, changed * 100.0 / kPixelCount,
				 peak[0], peak[1], peak[2], crc(reference), crc(candidate));
	return changed == 0;
}
}

void accuracy(Output& output, lv_display_t* panel, void (*wait_one_tick)(),
			  unsigned mask) {
	const auto* active = lv_display_get_buf_active(panel);
	if (lv_display_get_color_format(panel) != LV_COLOR_FORMAT_RGB565 ||
		lv_display_get_render_mode(panel) != LV_DISPLAY_RENDER_MODE_DIRECT ||
		active->header.stride != display::WIDTH * sizeof(uint16_t) ||
		active->data_size != kFrameBytes) {
		output.report("render_accuracy", false,
					  "expected the full headless RGB565 framebuffer");
		return;
	}
	auto* reference = static_cast<uint16_t*>(
		heap_caps_malloc(kFrameBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
	if (!reference) {
		output.report("render_accuracy", false,
					  "reference framebuffer allocation failed");
		return;
	}
	const auto* live = reinterpret_cast<const uint16_t*>(active->data);
	const auto previous = airgrep_render_study_flags;
	auto* timer = lv_display_get_refr_timer(panel);
	const bool paused = lv_timer_get_paused(timer);
	bool complete = true, consistent = true;
	output.print(
		"accuracy mask scene step pair changed_pixels percent max_r8 max_g8 "
		"max_b8 ref_crc32 test_crc32\n");
	{
		Measurement sample;
		const Run run(panel, sample);
		lv_timer_pause(timer);
		for (const auto& [scene, name] :
			 {std::pair{Scene::quiet, "quiet"},
			  {Scene::traffic, "traffic"},
			  {Scene::recovery, "recovery"},
			  {Scene::moving_band, "moving_band"},
			  {Scene::one_target, "one_target"},
			  {Scene::three_targets, "three_targets"},
			  {Scene::warning, "warning"}}) {
			for (const unsigned step : {1u, 7u, 8u}) {
				if (!capture_pixels(panel, sample, scene, step, 0, true,
									wait_one_tick)) {
					complete = false;
					break;
				}
				std::memcpy(reference, live, kFrameBytes);
				if (!capture_pixels(panel, sample, scene, step, mask, true,
									wait_one_tick)) {
					complete = false;
					break;
				}
				const bool exact =
					compare_pixels(output, mask, name, step, "full_vs_baseline",
								   reference, live);
				consistent &= mask != 0 || exact;
				std::memcpy(reference, live, kFrameBytes);
				if (!capture_pixels(panel, sample, scene, step, mask, false,
									wait_one_tick)) {
					complete = false;
					break;
				}
				consistent &= compare_pixels(output, mask, name, step,
											 "dirty_vs_full", reference, live);
			}
			if (!complete) {
				break;
			}
		}
		airgrep_render_study_flags = previous;
		wait_one_tick();
		update(Scene::traffic, 0);
		full_frame(panel);
	}
	if (!paused) {
		lv_timer_resume(timer);
	}
	heap_caps_free(reference);
	output.report("render_accuracy", complete && consistent,
				  !complete    ? "incomplete capture or buffer allocation"
				  : consistent ? "native frame comparisons completed"
							   : "inconsistent dirty/full or control frame");
}

namespace {
struct RecoveryCase {
	const char* name;
	unsigned start, sweep, sectors, step;
	bool mixed{};
};

void update_recovery(const RecoveryCase& test, unsigned frame,
					 Publication& model) {
	std::array<conflicts::Band, 32> bands{};
	for (unsigned i = 0; i < test.sectors; ++i) {
		const auto arc =
			test.mixed ? mixed_recovery_sector(i, frame)
					   : RecoveryArc{(test.start + i * 360 / test.sectors +
									  test.step * frame) %
										 360,
									 test.sweep};
		bands[i] = {static_cast<float>(arc.start),
					static_cast<float>(arc.start + arc.sweep),
					conflicts::BandRegion::recovery};
	}
	model.generations.bump(model.generations.daidalus);
	model.track_bands = std::span(bands).first(test.sectors);
	update(Scene::recovery, 0, true, &model);
	model.track_bands = {};
	model.generations.acknowledge();
}

bool measure_recovery(Output& output, lv_display_t* panel, Measurement& sample,
					  void (*wait_one_tick)(), const RecoveryCase& test,
					  unsigned mask, uint16_t* saved_candidate) {
	Publication model{};
	model.generations.resync = true;
	update_recovery(test, 0, model);
	const auto draw = [&](bool omit) {
		wait_one_tick();
		radar_recovery_study_omit = omit;
		full_frame(panel);
		return sample.last;
	};
	const unsigned before = sample.frames;
	airgrep_render_study_flags = mask;
	draw(true);
	radar_recovery_study_release();
	const auto lv_free = [] {
		lv_mem_monitor_t heap{};
		lv_mem_monitor(&heap);
		return static_cast<long>(heap.free_size);
	};
	const auto psram_free = [] {
		return static_cast<long>(
			heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
	};
	const auto lv_before = lv_free(), psram_before = psram_free();
	const auto control = draw(true);
	const auto cold = draw(false);
	const size_t cold_bytes = radar_recovery_study_bytes();
	std::array<Microseconds, kFrames> deltas{};
	Microseconds on_sum{}, off_sum{};
	for (unsigned i = 0; i < kFrames; ++i) {
		update_recovery(test, i + 1, model);
		const bool off_first = i % 2 == 0;
		const auto first = draw(off_first);
		const auto second = draw(!off_first);
		const auto on = off_first ? second : first;
		const auto off = off_first ? first : second;
		deltas[i] = on - off;
		on_sum += on;
		off_sum += off;
	}
	const long lv_used = lv_before - lv_free(),
			   psram_used = psram_before - psram_free();
	const size_t warm_bytes = radar_recovery_study_bytes();
	// Count tasks on separate frames. The draw hooks change the timings
	// substantially.
	const auto tasks = [&](bool omit) {
		DrawProfile profile;
		sample.profile = &profile;
		draw(omit);
		sample.profile = nullptr;
		return profile.calls("lv_draw_add_task");
	};
	const unsigned off_tasks = tasks(true), on_tasks = tasks(false);
	std::ranges::sort(deltas);
	output.print(
		"recovery %u %s pairs %u cold_off_ms %.2f cold_on_ms %.2f "
		"cold_delta_ms %+.2f "
		"mean_off_ms %.2f mean_on_ms %.2f median_delta_ms %+.2f p95_delta_ms "
		"%+.2f "
		"off_tasks %u on_tasks %u cold_cache_B %u warm_cache_B %u lv_used_B "
		"%ld psram_used_B %ld\n",
		mask, test.name, (unsigned)kFrames, Milliseconds(control).count(),
		Milliseconds(cold).count(), Milliseconds(cold - control).count(),
		Milliseconds(off_sum).count() / kFrames,
		Milliseconds(on_sum).count() / kFrames,
		Milliseconds(deltas[kFrames / 2 - 1] + deltas[kFrames / 2]).count() / 2,
		Milliseconds(deltas[(95 * kFrames + 99) / 100 - 1]).count(), off_tasks,
		on_tasks, (unsigned)cold_bytes, (unsigned)warm_bytes, lv_used,
		psram_used);
	const auto* live = reinterpret_cast<const uint16_t*>(
		lv_display_get_buf_active(panel)->data);
	std::memcpy(saved_candidate, live, kFrameBytes);
	update_recovery(test, kFrames + 1, model);
	radar_recovery_profile_t phases{};
	phases.now_us = []() -> int64_t {
		return std::chrono::duration_cast<Microseconds>(
				   Clock::now().time_since_epoch())
			.count();
	};
	radar_recovery_profile = &phases;
	draw(false);
	radar_recovery_profile = nullptr;
	if (phases.submit_us || phases.clear_us || phases.rings_us ||
		phases.spokes_us) {
		output.print(
			"recovery_phases %u %s frame %u clear_us %llu rings_us %llu "
			"spokes_us %llu submit_us %llu\n",
			mask, test.name, (unsigned)kFrames + 1,
			(unsigned long long)phases.clear_us,
			(unsigned long long)phases.rings_us,
			(unsigned long long)phases.spokes_us,
			(unsigned long long)phases.submit_us);
	}
	update_recovery(test, kFrames, model);
	airgrep_render_study_flags = mask & ~RENDER_STUDY_RECOVERY_VARIANTS;
	draw(false);
	const bool identical =
		compare_pixels(output, mask, test.name, kFrames,
					   "perimeter_vs_candidate", live, saved_candidate);
	const bool approximate = mask & RENDER_STUDY_RECOVERY_APPROXIMATE;
	return sample.frames == before + 2 * kFrames + 7 && off_tasks &&
		   on_tasks > off_tasks && (approximate || identical);
}
}

void recovery(Output& output, lv_display_t* panel, void (*wait_one_tick)(),
			  unsigned mask) {
	auto* candidate = static_cast<uint16_t*>(
		heap_caps_malloc(kFrameBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
	if (!candidate) {
		output.report("render_recovery", false,
					  "candidate framebuffer allocation failed");
		return;
	}
	const unsigned previous = airgrep_render_study_flags;
	Measurement sample;
	const Run run(panel, sample);
	bool ok = true;
	for (const auto test : {RecoveryCase{"mixed32", 0, 0, 32, 0, true},
							{"moving32", 1, 5, 32, 3},
							{"static32", 1, 5, 32, 0},
							{"1deg", 13, 1, 1, 0},
							{"45deg", 45, 45, 1, 0},
							{"180deg", 13, 180, 1, 0},
							{"359deg", 13, 359, 1, 0},
							{"360deg", 0, 360, 1, 0},
							{"north", 348, 27, 1, 0},
							{"moving", 20, 180, 1, 3},
							{"fragmented8", 2, 17, 8, 0},
							{"moving8", 2, 17, 8, 3}}) {
		ok &= measure_recovery(output, panel, sample, wait_one_tick, test, mask,
							   candidate);
	}
	radar_recovery_study_omit = false;
	radar_recovery_study_release();
	airgrep_render_study_flags = previous;
	wait_one_tick();
	update(Scene::traffic, 0);
	full_frame(panel);
	heap_caps_free(candidate);
	output.report(
		"render_recovery", ok,
		ok ? "paired full frames completed" : "incomplete comparison");
}

namespace {
Clock::duration atlas_yield_time;
void (*atlas_tick)();

void yield_atlas() {
	const auto start = Clock::now();
	atlas_tick();
	atlas_yield_time += Clock::now() - start;
}
}

void atlas(Output& output, lv_display_t* panel, void (*wait_one_tick)(),
		   unsigned mask) {
	constexpr unsigned heading_flags =
		RENDER_STUDY_DRAW | RENDER_STUDY_DRAW_FINE |
		RENDER_STUDY_DRAW_TEN_BOUNDED | RENDER_STUDY_DRAW_TEN |
		RENDER_STUDY_DRAW_EXTREME;
	constexpr unsigned steps = 8;
	const unsigned base = mask & ~heading_flags;
	const auto previous = airgrep_render_study_flags;
	auto* timer = lv_display_get_refr_timer(panel);
	const bool paused = lv_timer_get_paused(timer);
	lv_timer_pause(timer);
	bool ok = true;
	{
		const StudyBuffer buffer(panel, base);
		Measurement sample;
		const Run run(panel, sample);
		std::array<uint32_t, steps> ten_reference{};
		struct Mode {
			const char* name;
			unsigned flag;
			bool prewarm{};
		};
		for (const auto mode :
			 {Mode{"native", 0}, Mode{"5deg", RENDER_STUDY_DRAW_FINE},
			  Mode{"15deg", RENDER_STUDY_DRAW_EXTREME},
			  Mode{"bounded10", RENDER_STUDY_DRAW_TEN_BOUNDED},
			  Mode{"lazy10", RENDER_STUDY_DRAW_TEN},
			  Mode{"prewarm10", RENDER_STUDY_DRAW_TEN, true}}) {
			if (!buffer.valid()) {
				ok = false;
				break;
			}
			airgrep_render_study_flags = base;
			wait_one_tick();
			update(Scene::traffic, 0);
			full_frame(panel);
			radar_symbol_atlas_release();
			const auto free_before =
				heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
			airgrep_render_study_flags = base | mode.flag;
			if (mode.prewarm) {
				atlas_yield_time = {};
				atlas_tick = wait_one_tick;
				const auto start = Clock::now();
				const bool ready =
					radar_symbol_atlas_prewarm(panel, yield_atlas);
				const auto elapsed = Clock::now() - start;
				uint32_t count{}, bytes{};
				radar_symbol_atlas_usage(&count, &bytes);
				output.print(
					"atlas prep elapsed_ms %.2f work_ms %.2f masks %u pixel_B "
					"%u\n",
					Milliseconds(elapsed).count(),
					Milliseconds(elapsed - atlas_yield_time).count(),
					(unsigned)count, (unsigned)bytes);
				ok = ok && ready && count == 508;
			}
			std::array<uint32_t, steps> reference{};
			for (unsigned pass = 0; pass < 2; pass++) {
				Clock::duration total{}, draw{};
				Microseconds first{};
				const unsigned before = sample.frames;
				uint32_t prior_hits{}, prior_misses{};
				radar_symbol_atlas_lookups(&prior_hits, &prior_misses);
				for (unsigned i = 0; i < steps; i++) {
					wait_one_tick();
					const auto start = Clock::now();
					update(Scene::traffic, 4 * i);
					full_frame(panel);
					total += Clock::now() - start;
					draw += sample.last;
					if (i == 0) {
						first = sample.last;
					}
					const uint32_t crc = buffer.checksum();
					if (pass == 0) {
						reference[i] = crc;
					} else {
						ok = ok && reference[i] == crc;
					}
					if (mode.flag == RENDER_STUDY_DRAW_TEN_BOUNDED) {
						ten_reference[i] = crc;
					} else if (mode.flag == RENDER_STUDY_DRAW_TEN) {
						ok = ok && ten_reference[i] == crc;
					}
				}
				uint32_t count{}, bytes{};
				radar_symbol_atlas_usage(&count, &bytes);
				uint32_t hits{}, misses{};
				radar_symbol_atlas_lookups(&hits, &misses);
				const auto free_now = heap_caps_get_free_size(
					MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
				output.print(
					"atlas %s pass %u first_draw_ms %.2f mean_draw_ms %.2f "
					"mean_total_ms %.2f "
					"masks %u pixel_B %u psram_used_B %ld last_crc %08lx hits "
					"%u misses %u\n",
					mode.name, pass + 1, Milliseconds(first).count(),
					Milliseconds(draw).count() / steps,
					Milliseconds(total).count() / steps, (unsigned)count,
					(unsigned)bytes,
					static_cast<long>(free_before) -
						static_cast<long>(free_now),
					(unsigned long)reference.back(),
					(unsigned)(hits - prior_hits),
					(unsigned)(misses - prior_misses));
				ok = ok && sample.frames - before == steps;
			}
			radar_symbol_atlas_release();
			if (mode.flag == RENDER_STUDY_DRAW_TEN ||
				mode.flag == RENDER_STUDY_DRAW_TEN_BOUNDED) {
				uint32_t count{}, bytes{};
				radar_symbol_atlas_usage(&count, &bytes);
				const auto free_after = heap_caps_get_free_size(
					MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
				output.print(
					"atlas release %s masks %u pixel_B %u residual_psram_B "
					"%ld\n",
					mode.name, (unsigned)count, (unsigned)bytes,
					static_cast<long>(free_before) -
						static_cast<long>(free_after));
				ok = ok && count == 0 && bytes == 0;
			}
		}
		airgrep_render_study_flags = previous;
		wait_one_tick();
		update(Scene::traffic, 0);
		full_frame(panel);
	}
	if (!paused) {
		lv_timer_resume(timer);
	}
	output.report("render_atlas", ok,
				  "native, bounded, lazy and prewarmed heading comparisons");
}
#endif
}
