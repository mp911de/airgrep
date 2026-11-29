#include "display/render_study.h"
#define main moving_study_main
#include "moving.cpp"
#undef main

#include <unordered_map>
bool collect_masks = false, allocations = false;
unsigned total_small = 0, total_small_bytes = 0, small_live = 0, small_peak = 0,
		 outstanding = 0;
std::unordered_map<void*, unsigned> lives;
extern "C" void audit_alloc(void* p, size_t n) {
	if (!allocations || n >= 1024 || !p) {
		return;
	}
	total_small++;
	total_small_bytes += n;
	lives[p] = static_cast<unsigned>(n);
	outstanding++;
	small_live += n;
	small_peak = std::max(small_peak, small_live);
}
extern "C" void audit_free(void* p) {
	if (!allocations) {
		return;
	}
	auto it = lives.find(p);
	if (it != lives.end()) {
		small_live -= it->second;
		outstanding--;
		lives.erase(it);
	}
}
extern "C" void inspect_coverage(const char* kind, const lv_draw_buf_t* b) {
	if (!collect_masks) {
		return;
	}
	unsigned ink = 0, runs = 0, touched = 0, span = 0;
	const unsigned w = b->header.w, h = b->header.h;
	for (unsigned y = 0; y < h; y++) {
		auto* p = b->data + y * b->header.stride;
		unsigned left = w, right = 0;
		for (unsigned x = 0; x < w; x++) {
			if (p[x]) {
				ink++;
				if (x == 0 || !p[x - 1]) {
					runs++;
				}
				left = std::min(left, x);
				right = x;
			}
		}
		if (left <= right) {
			touched++;
			span += right - left + 1;
		}
	}
	std::printf("MASK,%s,%u,%u,%u,%u,%u,%u,%u\n", kind, w, h, w * h, ink, runs,
				touched, span);
}
int main() {
	lv_init();
	host::Pointer ptr;
	auto* p = study::create_panel(kWidth, kHeight, pixels, flushed, ptr);
	display::create(p, {});
	auto* screen = lv_display_get_screen_active(p);
	auto* r = lv_obj_find_by_name(screen, "radar");
	std::array<lv_area_t, 3> rect;
	unsigned hits[3] = {0};
	unsigned i = 0;
	for (const char* n : {"track", "zoom_out", "zoom_in"}) {
		auto* b = lv_obj_find_by_name(screen, n);
		lv_obj_update_layout(b);
		lv_obj_get_coords(b, &rect[i]);
		fprintf(stderr, "%s coords %d,%d,%d,%d\n", n, rect[i].x1, rect[i].y1,
				rect[i].x2, rect[i].y2);
		lv_obj_add_event_cb(
			b,
			[](lv_event_t* e) {
				if (lv_event_get_target(e) == lv_event_get_current_target(e)) {
					++*static_cast<unsigned*>(lv_event_get_user_data(e));
				}
			},
			LV_EVENT_DRAW_MAIN_BEGIN, hits + i);
		i++;
	}
	airgrep_render_study_flags |= RENDER_STUDY_GRID_CACHE;
	collect_masks = true;
	hwtest::render::update(hwtest::render::Scene::traffic, 0);
	lv_refr_now(p);
	collect_masks = false;
	auto previous = pixels;
	std::array<display::Target, 1> targets{};
	auto& t = targets[0];
	t.address = 0xabc123;
	t.kind = traffic::TargetKind::airliner;
	t.track_valid = true;
	t.track_deg = 91;
	t.radar_position = display::RadarPosition::inside_ring;
	t.distance_nm = 3.95;
	t.relative_altitude_ft = 12300;
	display::ViewState v{};
	v.fix = adsbee::Fix::fix_3d;
	v.radar_range_nm = 4;
	v.traffic = targets;
	v.traffic_inside = 1;
	v.wifi_network = "";
	v.wifi_password = "";
	std::array<std::vector<uint16_t>, 360> darts{};
	for (unsigned j = 0; j < 360; j++) {
		t.bearing_deg = j;
		display::update(v);
		lv_refr_now(p);
		if (j) {
			for (unsigned k = 0; k < 3; k++) {
				auto a = rect[k];
				unsigned changed = 0;
				for (int y = a.y1; y <= a.y2; y++) {
					for (int x = a.x1; x <= a.x2; x++) {
						if (pixels[y * 800 + x] != previous[y * 800 + x]) {
							changed++;
						}
					}
				}
				if (changed) {
					std::printf("CORNER,%u,%u,%u\n", j, k, changed);
				}
			}
		}
		for (unsigned y = 64; y < 180; y++) {
			darts[j].insert(darts[j].end(), pixels.begin() + y * 800 + 400,
							pixels.begin() + (y + 1) * 800);
		}
		if (j == 36 || j == 40) {
			char f[80];
			std::snprintf(f, sizeof f, "dart%u.png", j);
			png::write(f, pixels, 800, 480);
		}
		if (j == 219 || j == 220) {
			png::write(j == 219 ? "corner219.png" : "corner220.png", pixels,
					   800, 480);
		}
		previous = pixels;
	}
	for (int bucket : {5, 10}) {
		for (int j = 0; j < 360; j++) {
			int bin = (j + bucket / 2) / bucket * bucket % 360;
			unsigned n = 0;
			auto &a = darts[j], &b = darts[bin];
			for (size_t k = 0; k < a.size(); k++) {
				n += (a[k] != b[k]);
			}
			printf("DART,%d,%d,%d,%u\n", bucket, j, bin, n);
		}
	}
	airgrep_render_study_flags &= ~RENDER_STUDY_GRID_CACHE;
	for (const auto& scene :
		 {std::pair{hwtest::render::Scene::quiet, "quiet"},
		  std::pair{hwtest::render::Scene::traffic, "ordinary12"},
		  std::pair{hwtest::render::Scene::warning, "warning12"}}) {
		hwtest::render::update(scene.first, 0);
		lv_obj_invalidate(screen);
		lv_refr_now(p);
		lives.clear();
		total_small = total_small_bytes = small_live = small_peak =
			outstanding = 0;
		allocations = true;
		lv_obj_invalidate(screen);
		lv_refr_now(p);
		allocations = false;
		printf("SMALL,%s,%u,%u,%u,%u\n", scene.second, total_small,
			   total_small_bytes, small_peak, outstanding);
	}
	for (unsigned k = 0; k < 3; k++) {
		hits[k] = 0;
	}
	lv_obj_invalidate(r);
	lv_refr_now(p);
	printf("BUTTON-RADAR-ONLY,%u,%u,%u\n", hits[0], hits[1], hits[2]);
	radar_symbol_atlas_release();
	for (unsigned pass = 1; pass <= 2; pass++) {
		for (auto [scene, lab] :
			 {std::pair{hwtest::render::Scene::quiet, "quiet"},
			  std::pair{hwtest::render::Scene::traffic, "traffic"},
			  std::pair{hwtest::render::Scene::recovery, "recovery"}}) {
			for (bool full : {false, true}) {
				for (unsigned step = 0; step <= 20; step++) {
					uint32_t h0, m0, h1, m1;
					radar_symbol_atlas_lookups(&h0, &m0);
					hwtest::render::update(scene, step);
					if (full || !step) {
						lv_obj_invalidate(screen);
					}
					lv_refr_now(p);
					radar_symbol_atlas_lookups(&h1, &m1);
					printf("ATLAS,%u,%s,%s,%u,%u,%u\n", pass, lab,
						   full ? "full" : "dirty", step, h1 - h0, m1 - m0);
				}
			}
		}
	}
}
