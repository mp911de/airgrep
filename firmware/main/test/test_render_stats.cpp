#include "display/render_stats.hpp"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

namespace {
using display::RenderPhase;
using display::RenderStats;

constexpr int64_t kMs = 1000;

// A frame of two areas: 4 ms of rendering and 3 ms of flushing.
void frame(RenderStats& stats, int64_t start_us) {
	stats.enter(RenderPhase::render, start_us);
	stats.enter(RenderPhase::flush, start_us + 1 * kMs);
	stats.enter(RenderPhase::render, start_us + 2 * kMs);
	stats.enter(RenderPhase::flush, start_us + 5 * kMs);
	stats.enter(RenderPhase::idle, start_us + 7 * kMs);
}

void a_frame_splits_into_render_and_flush_time() {
	RenderStats stats;
	frame(stats, 100 * kMs);
	const auto reading = stats.read(110 * kMs);
	TEST_ASSERT_EQUAL(1, reading.frames);
	TEST_ASSERT_EQUAL(4 * kMs, reading.render_us);
	TEST_ASSERT_EQUAL(3 * kMs, reading.flush_us);
	TEST_ASSERT_EQUAL(static_cast<int>(RenderPhase::idle),
					  static_cast<int>(reading.phase));
}

void fps_counts_the_frames_of_the_last_second() {
	RenderStats stats;
	for (int i = 0; i < 100; i++) {
		frame(stats, i * 20 * kMs);
	}
	TEST_ASSERT_EQUAL(50, stats.read(2000 * kMs).fps);
	TEST_ASSERT_EQUAL(0, stats.read(5000 * kMs).fps);
	TEST_ASSERT_EQUAL(100, stats.read(5000 * kMs).frames);
}

void the_longest_times_are_those_of_the_frames_kept() {
	RenderStats stats;
	stats.enter(RenderPhase::render, 0);
	stats.enter(RenderPhase::flush, 30 * kMs);
	stats.enter(RenderPhase::idle, 50 * kMs);
	frame(stats, 100 * kMs);
	auto reading = stats.read(200 * kMs);
	TEST_ASSERT_EQUAL(4 * kMs, reading.render_us);
	TEST_ASSERT_EQUAL(30 * kMs, reading.longest_render_us);
	TEST_ASSERT_EQUAL(20 * kMs, reading.longest_flush_us);

	for (size_t i = 0; i < RenderStats::kFramesKept; i++) {
		frame(stats, (300 + 20 * static_cast<int64_t>(i)) * kMs);
	}
	reading = stats.read(5000 * kMs);
	TEST_ASSERT_EQUAL(4 * kMs, reading.longest_render_us);
	TEST_ASSERT_EQUAL(3 * kMs, reading.longest_flush_us);
}

void a_stop_shows_its_phase_and_how_long_it_lasts() {
	RenderStats stats;
	frame(stats, 0);
	stats.enter(RenderPhase::render, 100 * kMs);
	stats.enter(RenderPhase::flush, 102 * kMs);
	const auto reading = stats.read(1602 * kMs);
	TEST_ASSERT_EQUAL(static_cast<int>(RenderPhase::flush),
					  static_cast<int>(reading.phase));
	TEST_ASSERT_EQUAL(1500 * kMs, reading.silent_us);
	TEST_ASSERT_EQUAL(1, reading.frames);
}

void an_idle_thread_that_runs_is_not_silent() {
	RenderStats stats;
	frame(stats, 0);
	stats.alive(900 * kMs);
	TEST_ASSERT_EQUAL(100 * kMs, stats.read(1000 * kMs).silent_us);
}
}

int main() {
	UNITY_BEGIN();
	RUN_TEST(a_frame_splits_into_render_and_flush_time);
	RUN_TEST(fps_counts_the_frames_of_the_last_second);
	RUN_TEST(the_longest_times_are_those_of_the_frames_kept);
	RUN_TEST(a_stop_shows_its_phase_and_how_long_it_lasts);
	RUN_TEST(an_idle_thread_that_runs_is_not_silent);
	return UNITY_END();
}
