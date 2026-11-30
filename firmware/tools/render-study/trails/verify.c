#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "lookup-mask.h"
#include "radar_track.c"
unsigned airgrep_render_study_flags = RENDER_STUDY_GEOMETRY;
enum { SIDE = 155, STRIDE = 160, N = STRIDE * SIDE };
static uint8_t ref[N], out[N];
static int top, left, right, bottom;
static void reference(void* unused, int32_t x, int32_t y, int32_t length,
					  uint8_t opa) {
	if (y < top || y > bottom) {
		return;
	}
	int end = x + length;
	if (x < left) {
		x = left;
	}
	if (end > right + 1) {
		end = right + 1;
	}
	if (x < end) {
		memset(ref + (y - top) * STRIDE + x - left, opa, end - x);
	}
}
static uint32_t seed = 1238762u;
static uint32_t randbits(void) {
	seed = seed * 1664525u + 1013904223u;
	return seed;
}
static float rr(float scale) {
	return (float)(randbits() >> 8) * 0x1p-24f * scale;
}
int main(int argc, char** argv) {
	const char* renderer = argc > 2 ? argv[2] : "lookup";
	if (argc > 3 ||
		(strcmp(renderer, "lookup") && strcmp(renderer, "ribbon"))) {
		fprintf(stderr, "usage: %s [path-count] [lookup|ribbon]\n", argv[0]);
		return 2;
	}
	void (*render)(uint8_t*, int, int, int, int, int, const radar_tail_part_t*,
				   unsigned) = strcmp(renderer, "ribbon") == 0
								   ? radar_track_ribbon
								   : trail_lookup_mask;
	unsigned total = argc > 1 ? atoi(argv[1]) : 25000, stages = 0;
	unsigned long long matched = 0;
	double baseline = 0, fast = 0;
	for (unsigned i = 0; i < total; i++) {
		radar_point_t path[61] = {{0, 0}};
		unsigned n = 2 + randbits() % 60, kind = i % 9;
		float orientation = rr(6.28f), sign = randbits() >> 31 ? 1 : -1,
			  step = rr(5) + 0.1f;
		for (unsigned j = 1; j < n; j++) {
			float a = orientation;
			switch (kind) {
				case 0:
					a = 0;
					break;
				case 1:
					a = M_PI / 2;
					break;
				case 2:
					a = (float)M_PI / 4;
					break;
				case 3:
					a = orientation + j * .06f;
					break;
				case 4:
					a = orientation + (j < n / 2 ? 0 : (float)M_PI - .12f);
					break;
				case 5:
					a = orientation + rr(6.28f);
					break;
				case 6:
					a = orientation + .02f * sinf(j * 0.37f);
					break;
				case 7:
					if (j % 3 == 0) {
						path[j] = path[j - 1];
						continue;
					}
					break;
				default:
					a = orientation + .5f * sinf(j * .2f);
			}
			path[j] = (radar_point_t){path[j - 1].x + step * cosf(a),
									  path[j - 1].y + sign * step * sinf(a)};
		}
		radar_tail_part_t parts[75];
		unsigned count = radar_track_tail(path, n, parts);
		if (i % 19 == 0) {
			parts[0] = (radar_tail_part_t){{rr(12) - 6, rr(15) - 7}, {0, 0}, 3};
			parts[0].to = parts[0].from;
			count = 1;
		}
		if (!count) {
			continue;
		}
		left = top = -77;
		right = bottom = 77;
		if (i % 3 == 0) {
			left += randbits() % 57;
			top += randbits() % 43;
			right -= randbits() % 31;
			bottom -= randbits() % 53;
		}
		memset(ref, 0, N);
		memset(out, 0, N);
		clock_t a = clock();
		radar_track_tail_runs(parts, count, RADAR_STROKE_WIDTH_PX, reference,
							  NULL);
		clock_t b = clock();
		render(out, STRIDE, left, top, right, bottom, parts, count);
		clock_t c = clock();
		if (memcmp(ref, out, N)) {
			for (unsigned k = 0; k < N; k++) {
				if (ref[k] != out[k]) {
					fprintf(
						stderr,
						"mismatch i=%u type=%u p=%u x=%d y=%d ref=%u got=%u\n",
						i, kind, count, (int)(k % STRIDE) + left,
						(int)(k / STRIDE) + top, ref[k], out[k]);
					break;
				}
			}
			return 1;
		}
		baseline += (b - a);
		fast += (c - b);
		stages += count;
		matched += (bottom - top + 1) * (right - left + 1);
	}
	printf(
		"%u deterministic paths, %u segments, %llu A8 pixel comparisons, all "
		"equal. Host raster %.3f s vs %.3f s\n",
		total, stages, matched, baseline / CLOCKS_PER_SEC,
		fast / CLOCKS_PER_SEC);
}
