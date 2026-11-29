#include <zlib.h>

#include <array>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string_view>
#include <vector>

#include "atomic/prewarm.hpp"
#include "display/display.hpp"
#include "host_panel.hpp"
#include "partial-panel.hpp"
#include "png.hpp"
#include "render_benchmark.cpp"

namespace {
constexpr int kWidth = 800, kHeight = 480, kSteps = 21;
constexpr std::array kScenes = {"quiet", "traffic", "recovery"};
std::vector<uint16_t> pixels(kWidth* kHeight);
std::filesystem::path directory;
unsigned frames;
bool recording;

bool write_frame(const char* scene, unsigned step, bool full) {
	char name[64];
	std::snprintf(name, sizeof name, "%s-%02u-%s.png", scene, step,
				  full ? "full" : "dirty");
	if (step == 8) {
		std::printf("%s,%s,%08lx\n", scene, full ? "full" : "dirty",
					crc32(0, reinterpret_cast<const Bytef*>(pixels.data()),
						  static_cast<uInt>(pixels.size() * sizeof(uint16_t))));
	}
	return png::write((directory / name).c_str(), pixels, kWidth, kHeight);
}

void flushed(lv_display_t* panel, const lv_area_t*, uint8_t*) {
	if (recording && lv_display_flush_is_last(panel)) {
		const unsigned series = frames / kSteps;
		if (series >= 2 * kScenes.size()) {
			std::abort();
		}
		if (!write_frame(kScenes[series / 2], frames % kSteps,
						 series % 2 != 0)) {
			std::abort();
		}
		++frames;
	}
	lv_display_flush_ready(panel);
}
}

void hwtest::Output::print(const char* format, ...) {
	std::va_list args;
	va_start(args, format);
	std::vfprintf(stream_, format, args);
	va_end(args);
}

void hwtest::Output::report(const char* name, bool pass, const char* detail) {
	std::fprintf(stream_, "%s %s %s\n", name, pass ? "PASS" : "FAIL", detail);
	if (!pass) {
		std::abort();
	}
}

bool capture_steps(lv_display_t* panel, hwtest::render::Scene scene,
				   const char* label) {
	for (bool full : {false, true}) {
		for (unsigned step = 0; step <= 8; ++step) {
			hwtest::render::update(scene, step);
			if (full || step == 0) {
				lv_obj_invalidate(lv_display_get_screen_active(panel));
			}
			lv_refr_now(panel);
			if (!write_frame(label, step, full)) {
				return false;
			}
		}
	}
	return true;
}

int main(int argc, char** argv) {
	bool warning = argc == 3 && std::string_view(argv[2]) == "--warning";
	if (argc != 2 && !warning) {
		return 2;
	}
	directory = argv[1];
	lv_init();
	host::Pointer pointer;
	auto* panel =
		study::create_panel(kWidth, kHeight, pixels, flushed, pointer);
	display::create(panel, {});
	study::prewarm_if_requested(panel);
	if (warning) {
		return capture_steps(panel, hwtest::render::Scene::warning, "warning")
				   ? 0
				   : 1;
	}
	hwtest::Output out(stdout);
	hwtest::render::single(out, panel);
	recording = true;
	hwtest::render::periodic(out, panel, [] { lv_tick_inc(10); });
	if (frames != kSteps * kScenes.size() * 2) {
		return 1;
	}
	recording = false;
	using hwtest::render::Scene;
	for (const auto& [scene, label] :
		 {std::pair{Scene::moving_band, "moving_band"},
		  {Scene::one_target, "one_target"},
		  {Scene::three_targets, "three_targets"}}) {
		if (!capture_steps(panel, scene, label)) {
			return 1;
		}
	}
	return 0;
}
