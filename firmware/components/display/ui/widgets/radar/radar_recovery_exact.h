#ifndef AIRGREP_RADAR_RECOVERY_EXACT_H
#define AIRGREP_RADAR_RECOVERY_EXACT_H

/* Private to radar.c. Tile layers preserve the original order at pixels shared by two dashes. */
enum { RECOVERY_TILE = 32 };

typedef struct recovery_tile {
    lv_draw_buf_t * mask;
    struct recovery_tile * overlap;
    bool used;
} recovery_tile_t;

typedef struct {
    int32_t outer, origin, side;
    bool failed;
    uint32_t count, bytes;
    uint8_t * coverage;
    bool fast;
    bool prepared;
    lv_draw_buf_t * dense;
    uint32_t strip_count;
    lv_area_t strips[16];
    radar_wedge_t wedges[RADAR_MAX_WEDGES];
    recovery_tile_t tiles[];
} recovery_exact_t;

#include "radar_recovery_prepared.h"

typedef void (*recovery_dash_cb_t)(void *, radar_point_t, radar_point_t);

static void recovery_visit_circle(int32_t radius, recovery_dash_cb_t emit, void * user) {
    const float r = (float)radius;
    const float length = 2 * (float)M_PI * r;
    const int32_t count = (int32_t)ceilf(length / (RECOVERY_DASH + RECOVERY_GAP));
    for(int32_t dash = 0; dash < count; dash++) {
        const float along = (float)dash * (RECOVERY_DASH + RECOVERY_GAP);
        const float from = along / r;
        const float to = LV_MIN(along + RECOVERY_DASH, length) / r;
        emit(user, (radar_point_t){sinf(from) * r, -cosf(from) * r}, (radar_point_t){sinf(to) * r, -cosf(to) * r});
    }
}

static void recovery_visit_dashes(const radar_track_bands_t * bands, int32_t outer, recovery_dash_cb_t emit,
                                  void * user) {
    for(uint32_t i = 0; i < bands->wedge_count; i++) {
        const radar_wedge_t * wedge = &bands->wedges[i];
        if(wedge->level != RADAR_BAND_RECOVERY) {
            continue;
        }
        if(wedge->sweep_deg >= 360) {
            recovery_visit_circle(outer, emit, user);
            recovery_visit_circle(WEDGE_INNER_RADIUS_PX, emit, user);
            continue;
        }
        const float length = radar_bands_edge_length(wedge, WEDGE_INNER_RADIUS_PX, outer);
        const int32_t count = (int32_t)ceilf(length / (RECOVERY_DASH + RECOVERY_GAP));
        for(int32_t dash = 0; dash < count; dash++) {
            const float along = (float)dash * (RECOVERY_DASH + RECOVERY_GAP);
            emit(user, radar_bands_edge(wedge, WEDGE_INNER_RADIUS_PX, outer, along),
                 radar_bands_edge(wedge, WEDGE_INNER_RADIUS_PX, outer, LV_MIN(along + RECOVERY_DASH, length)));
        }
    }
}

static void recovery_exact_release(void ** slot) {
    recovery_exact_t * cache = *slot;
    if(!cache) {
        return;
    }
    for(int32_t i = 0; i < cache->side * cache->side; i++) {
        recovery_tile_t * tile = &cache->tiles[i];
        while(tile) {
            recovery_tile_t * next = tile->overlap;
            if(tile->mask) {
                lv_image_cache_drop(tile->mask);
                lv_draw_buf_destroy(tile->mask);
            }
            if(tile != &cache->tiles[i]) {
                lv_free(tile);
            }
            tile = next;
        }
    }
    if(cache->dense) {
        lv_image_cache_drop(cache->dense);
        lv_draw_buf_destroy(cache->dense);
    }
    lv_free(cache->coverage);
    lv_free(cache);
    *slot = NULL;
}

static uint32_t recovery_exact_bytes(const void * slot) {
    const recovery_exact_t * cache = slot;
    return cache ? cache->bytes : 0;
}

static recovery_tile_t * recovery_use_tile(recovery_exact_t * cache, recovery_tile_t * tile) {
    if(!tile->used) {
        if(!tile->mask) {
            tile->mask = lv_draw_buf_create(RECOVERY_TILE, RECOVERY_TILE, LV_COLOR_FORMAT_A8, LV_STRIDE_AUTO);
            if(!tile->mask) {
                cache->failed = true;
                return NULL;
            }
            cache->bytes += sizeof(*tile->mask) + tile->mask->data_size;
        } else {
            lv_image_cache_drop(tile->mask);
        }
        lv_draw_buf_clear(tile->mask, NULL);
        tile->used = true;
    }
    return tile;
}

static void recovery_overlap(recovery_exact_t * cache, recovery_tile_t * tile, int32_t x, int32_t y, uint8_t alpha) {
    do {
        if(!tile->overlap) {
            tile->overlap = lv_malloc_zeroed(sizeof(*tile));
            if(!tile->overlap) {
                cache->failed = true;
                return;
            }
            cache->bytes += sizeof(*tile);
        }
        tile = recovery_use_tile(cache, tile->overlap);
        if(!tile) {
            return;
        }
        uint8_t * pixel = tile->mask->data + (size_t)y * tile->mask->header.stride + x;
        if(!*pixel) {
            *pixel = alpha;
            return;
        }
    } while(true);
}

static void recovery_exact_dash(void * user, radar_point_t from, radar_point_t to) {
    recovery_exact_t * cache = user;
    if(cache->failed) {
        return;
    }
    const float length = hypotf(to.x - from.x, to.y - from.y);
    if(length <= RADAR_STROKE_WIDTH_PX) {
        return;
    }
    const float cut = RADAR_STROKE_WIDTH_PX / 2.0f / length;
    const float at_x = roundf(from.x), at_y = roundf(from.y);
    const int32_t offset_x = cache->origin + (int32_t)at_x, offset_y = cache->origin + (int32_t)at_y;
    const radar_point_t a = {from.x + (to.x - from.x) * cut - at_x, from.y + (to.y - from.y) * cut - at_y};
    const radar_point_t b = {to.x - (to.x - from.x) * cut - at_x, to.y - (to.y - from.y) * cut - at_y};
    const float dx = b.x - a.x, dy = b.y - a.y, len2 = dx * dx + dy * dy;
    const float reach = (RADAR_STROKE_WIDTH_PX + 1) * 0.5f;
    const int32_t x0 = (int32_t)ceilf(fminf(a.x, b.x) - reach - 0.5f);
    const int32_t x1 = (int32_t)floorf(fmaxf(a.x, b.x) + reach - 0.5f);
    const int32_t y0 = (int32_t)ceilf(fminf(a.y, b.y) - reach - 0.5f);
    const int32_t y1 = (int32_t)floorf(fmaxf(a.y, b.y) + reach - 0.5f);
    if(cache->dense) {
        const float inverse = len2 > 0 ? 1 / len2 : 0;
        for(int32_t y = y0; y <= y1; y++) {
            uint8_t * row = cache->dense->data + (size_t)(y + offset_y) * cache->dense->header.stride + offset_x;
            float cy = (float)y + 0.5f;
            for(int32_t x = x0; x <= x1; x++) {
                float cx = (float)x + 0.5f;
                float f = fminf(fmaxf(((cx - a.x) * dx + (cy - a.y) * dy) * inverse, 0), 1);
                float ex = (a.x + dx * f) - cx, ey = (a.y + dy * f) - cy;
                float d2 = ex * ex + ey * ey;
                if(d2 < 4) {
                    uint8_t alpha = cache->coverage[(int32_t)(d2 * 256 + 0.5f)];
                    if(alpha > LV_OPA_MIN) {
                        recovery_combine(&row[x], alpha);
                    }
                }
            }
        }
        return;
    }
    for(int32_t y = y0; y <= y1; y++) {
        const float cy = (float)y + 0.5f;
        const int32_t py = offset_y + y;
        recovery_tile_t * row = cache->tiles + (size_t)(py / RECOVERY_TILE) * (size_t)cache->side;
        for(int32_t x = x0; x <= x1; x++) {
            const float cx = (float)x + 0.5f;
            const float projection = (cx - a.x) * dx + (cy - a.y) * dy;
            const float fraction = len2 > 0 ? fminf(fmaxf(projection / len2, 0), 1) : 0;
            const float ex = (a.x + dx * fraction) - cx, ey = (a.y + dy * fraction) - cy;
            const float d2 = ex * ex + ey * ey;
            if(d2 >= reach * reach + 0.0001f) {
                continue;
            }
            uint8_t alpha = LV_OPA_COVER;
            if(d2 >= (reach - 1) * (reach - 1) - 0.0001f) {
                const float coverage = fminf(reach - hypotf(ex, ey), 1);
                if(coverage <= 0) {
                    continue;
                }
                alpha = (uint8_t)lroundf(coverage * 255);
                if(alpha <= LV_OPA_MIN) {
                    continue;
                }
            }
            const int32_t px = offset_x + x;
            recovery_tile_t * tile = recovery_use_tile(cache, &row[px / RECOVERY_TILE]);
            if(!tile) {
                return;
            }
            const int32_t tx = px % RECOVERY_TILE, ty = py % RECOVERY_TILE;
            uint8_t * pixel = tile->mask->data + (size_t)ty * tile->mask->header.stride + tx;
            if(*pixel) {
                recovery_overlap(cache, tile, tx, ty, alpha);
            } else {
                *pixel = alpha;
            }
            if(cache->failed) {
                return;
            }
        }
    }
}

/* Sample all complete dashes on a spoke in one narrow strip. The distance along the
 * spoke keeps the same 8/6 phase as the continuous outline, including its return side. */
static void recovery_fast_spoke(recovery_exact_t * cache, int32_t bearing, float begin, float end) {
    enum { SUB = 1024, PERIOD = (RECOVERY_DASH + RECOVERY_GAP) * SUB };
    const float dx = sinf((float)bearing * radians_per_degree), dy = -cosf((float)bearing * radians_per_degree);
    const bool vertical = fabsf(dy) >= fabsf(dx);
    const float directed = vertical ? dy : dx;
    const float major = fabsf(directed), minor = vertical ? dx : dy;
    const int32_t u = (int32_t)lroundf(major * 65536), v = (int32_t)lroundf(minor * 65536);
    const int32_t begin_q = (int32_t)lroundf(begin * SUB), end_q = (int32_t)lroundf(end * SUB);
    const float slope = minor / major;
    const int32_t reach = (int32_t)ceilf(2.0f / major);
    const int32_t first = (int32_t)floorf(begin * major) - 3, last = (int32_t)ceilf(end * major) + 3;
    for(int32_t j = first; j <= last; j++) {
        int32_t middle = (int32_t)floorf(((float)j + 0.5f) * slope);
        int32_t k0 = middle - reach - 1, k1 = middle + reach;
        int32_t along = (2 * j + 1) * u + (2 * k0 + 1) * v;
        int32_t across = (2 * k0 + 1) * u - (2 * j + 1) * v;
        const int32_t screen_major = directed > 0 ? j : -j - 1;
        for(int32_t k = k0; k <= k1; k++, along += 2 * v, across += 2 * u) {
            const int32_t p = across >> 7;
            if(p <= -2 * SUB || p >= 2 * SUB) {
                continue;
            }
            const int32_t radial = along >> 7;
            if(radial < begin_q - SUB / 2 || radial > end_q + SUB / 2) {
                continue;
            }
            int32_t phase = (radial - begin_q + 3 * SUB) % PERIOD - 3 * SUB;
            int32_t cap = LV_MAX(LV_MAX(3 * SUB / 2 - phase, phase - (RECOVERY_DASH * SUB - 3 * SUB / 2)), 0);
            if(cap >= 2 * SUB) {
                continue;
            }
            const int32_t squared = p * p + cap * cap;
            if(squared >= 4 * SUB * SUB) {
                continue;
            }
            uint8_t alpha = cache->coverage[(squared + 2048) >> 12];
            if(alpha <= LV_OPA_MIN) {
                continue;
            }
            const int32_t x = cache->origin + (vertical ? k : screen_major);
            const int32_t y = cache->origin + (vertical ? screen_major : k);
            recovery_tile_t * tile = &cache->tiles[(y / RECOVERY_TILE) * cache->side + x / RECOVERY_TILE];
            if(!tile->used && !recovery_use_tile(cache, tile)) {
                return;
            }
            const int32_t tx = x % RECOVERY_TILE, ty = y % RECOVERY_TILE;
            uint8_t * pixel = tile->mask->data + (size_t)ty * tile->mask->header.stride + tx;
            if(*pixel) {
                recovery_overlap(cache, tile, tx, ty, alpha);
            } else {
                *pixel = alpha;
            }
            if(cache->failed) {
                return;
            }
        }
    }
}

static void recovery_draw_spoke(recovery_exact_t * cache, int32_t bearing, float begin, float end, bool outward) {
#if RECOVERY_RAYS_AVAILABLE
    if(cache->dense) {
        recovery_prepared_spoke(cache, bearing, begin, end, outward);
        return;
    }
#else
    (void)outward;
#endif
    recovery_fast_spoke(cache, bearing, begin, end);
}

static void recovery_fast_wedge(recovery_exact_t * cache, const radar_wedge_t * wedge, int32_t outer) {
    const int32_t pitch = RECOVERY_DASH + RECOVERY_GAP;
    const float inner = WEDGE_INNER_RADIUS_PX;
    const float side = (float)outer - inner;
    const float back = side + (float)wedge->sweep_deg * radians_per_degree * (float)outer;
    const float length = radar_bands_edge_length(wedge, WEDGE_INNER_RADIUS_PX, outer);
    const int32_t count = (int32_t)ceilf(length / (float)pitch);
    for(int32_t n = 0; n < count && !cache->failed; n++) {
        float along = (float)(n * pitch);
        if(n == 0 && RECOVERY_DASH <= side) {
            n = (int32_t)floorf((side - RECOVERY_DASH) / (float)pitch);
            float end = inner + (float)(n * pitch + RECOVERY_DASH);
            recovery_draw_spoke(cache, wedge->start_deg, inner, end, true);
        } else if(along >= back && along + RECOVERY_DASH <= back + side) {
            int32_t last = (int32_t)floorf((back + side - RECOVERY_DASH) / (float)pitch);
            float begin = (float)outer - ((float)(last * pitch + RECOVERY_DASH) - back);
            float end = (float)outer - (along - back);
            int32_t bearing = wedge->start_deg + wedge->sweep_deg;
            recovery_draw_spoke(cache, bearing, begin, end, false);
            n = last;
        } else {
            recovery_exact_dash(
                cache, radar_bands_edge(wedge, WEDGE_INNER_RADIUS_PX, outer, along),
                radar_bands_edge(wedge, WEDGE_INNER_RADIUS_PX, outer, LV_MIN(along + RECOVERY_DASH, length)));
        }
    }
}

static bool recovery_exact_draw(void ** slot, lv_layer_t * layer, const radar_track_bands_t * bands, lv_point_t center,
                                int32_t outer, lv_color_t color) {
    if(outer < WEDGE_INNER_RADIUS_PX || outer > INT16_MAX / 2 ||
       (airgrep_render_study_flags & RENDER_STUDY_GEOMETRY_EXTREME)) {
        return false;
    }
    recovery_exact_t * cache = *slot;
    const bool prepared = (airgrep_render_study_flags & RENDER_STUDY_RECOVERY_PREPARED_BATCH) != 0;
    const bool fast = (prepared || (airgrep_render_study_flags & RENDER_STUDY_RECOVERY_FAST_BATCH)) && outer <= 4096;
    if(cache && (cache->outer != outer || cache->fast != fast || cache->prepared != prepared)) {
        recovery_exact_release(slot);
        cache = NULL;
    }
    uint32_t count = 0;
    bool changed = false;
    for(uint32_t i = 0; i < bands->wedge_count; i++) {
        const radar_wedge_t * wedge = &bands->wedges[i];
        if(wedge->level != RADAR_BAND_RECOVERY) {
            continue;
        }
        changed |= !cache || count >= cache->count || cache->wedges[count].start_deg != wedge->start_deg ||
                   cache->wedges[count].sweep_deg != wedge->sweep_deg;
        count++;
    }
    if(!count) {
        return true;
    }
    if(!cache) {
        const int32_t origin = outer + RADAR_STROKE_WIDTH_PX;
        const int32_t side = (2 * origin + 1 + RECOVERY_TILE - 1) / RECOVERY_TILE;
        const size_t bytes = sizeof(*cache) + (size_t)side * (size_t)side * sizeof(recovery_tile_t);
        cache = lv_malloc_zeroed(bytes);
        if(!cache) {
            return false;
        }
        cache->outer = outer;
        cache->origin = origin;
        cache->side = side;
        cache->bytes = (uint32_t)bytes;
        *slot = cache;
        cache->fast = fast;
        cache->prepared = prepared;
        if(fast) {
            cache->coverage = lv_malloc(1025);
            if(!cache->coverage) {
                recovery_exact_release(slot);
                return false;
            }
            cache->bytes += 1025;
            for(int32_t i = 0; i <= 1024; i++) {
                float alpha = fminf(1, 2 - sqrtf((float)i / 256.f));
                cache->coverage[i] = (uint8_t)lroundf(255 * alpha);
            }
        }
    }
    const bool cropped = prepared && (airgrep_render_study_flags & RENDER_STUDY_RECOVERY_CROPPED_BANKS);
    changed |= cache->count != count || (cache->dense && cropped != (cache->strip_count > 0));
    if(changed) {
        if(cache->dense && count <= 4) {
            cache->bytes -= sizeof(*cache->dense) + cache->dense->data_size;
            lv_image_cache_drop(cache->dense);
            lv_draw_buf_destroy(cache->dense);
            cache->dense = NULL;
            cache->strip_count = 0;
        }
        if(RECOVERY_RAYS_AVAILABLE && prepared && outer == 176 && count > 4 && !cache->dense) {
            const uint32_t diameter = (uint32_t)(2 * cache->origin + 1);
            cache->dense = lv_draw_buf_create(diameter, diameter, LV_COLOR_FORMAT_A8, LV_STRIDE_AUTO);
            if(!cache->dense) {
                recovery_exact_release(slot);
                return false;
            }
            cache->bytes += sizeof(*cache->dense) + cache->dense->data_size;
        }
        if(cache->dense) {
            lv_image_cache_drop(cache->dense);
            if(cropped) {
                cache->strip_count = (uint32_t)recovery_clear_disk(cache->dense, cache->origin, cache->strips);
            } else {
                cache->strip_count = 0;
                lv_draw_buf_clear(cache->dense, NULL);
            }
        }
        cache->count = 0;
        for(uint32_t i = 0; i < bands->wedge_count; i++) {
            if(bands->wedges[i].level == RADAR_BAND_RECOVERY) {
                cache->wedges[cache->count++] = bands->wedges[i];
            }
        }
        for(int32_t i = 0; i < cache->side * cache->side; i++) {
            for(recovery_tile_t * tile = &cache->tiles[i]; tile; tile = tile->overlap) {
                tile->used = false;
            }
        }
        if(fast) {
            for(uint32_t i = 0; i < cache->count; i++) {
                if(cache->wedges[i].sweep_deg >= 360) {
                    recovery_visit_circle(outer, recovery_exact_dash, cache);
                    recovery_visit_circle(WEDGE_INNER_RADIUS_PX, recovery_exact_dash, cache);
                } else {
                    recovery_fast_wedge(cache, &cache->wedges[i], outer);
                }
            }
        } else {
            recovery_visit_dashes(bands, outer, recovery_exact_dash, cache);
        }
        if(cache->failed) {
            recovery_exact_release(slot);
            return false;
        }
    }
    lv_draw_image_dsc_t image;
    lv_draw_image_dsc_init(&image);
    image.recolor = color;
    image.recolor_opa = LV_OPA_COVER;
    if(cache->dense) {
        if(changed) {
            lv_draw_buf_flush_cache(cache->dense, NULL);
        }
        const int32_t r = cache->origin;
        const lv_area_t area = {center.x - r, center.y - r, center.x + r, center.y + r};
        image.src = cache->dense;
        if(!cache->strip_count) {
            lv_draw_image(layer, &image, &area);
        } else {
            const lv_area_t original_clip = layer->_clip_area;
            for(uint32_t i = 0; i < cache->strip_count; i++) {
                lv_area_t rect = cache->strips[i];
                lv_area_move(&rect, area.x1, area.y1);
                if(lv_area_intersect(&layer->_clip_area, &original_clip, &rect)) {
                    lv_draw_image(layer, &image, &area);
                }
            }
            layer->_clip_area = original_clip;
        }
        return true;
    }
    for(int32_t i = 0; i < cache->side * cache->side; i++) {
        const int32_t x = center.x - cache->origin + (i % cache->side) * RECOVERY_TILE;
        const int32_t y = center.y - cache->origin + (i / cache->side) * RECOVERY_TILE;
        const lv_area_t area = {x, y, x + RECOVERY_TILE - 1, y + RECOVERY_TILE - 1};
        for(recovery_tile_t * tile = &cache->tiles[i]; tile && tile->used; tile = tile->overlap) {
            if(changed) {
                lv_draw_buf_flush_cache(tile->mask, NULL);
            }
            image.src = tile->mask;
            lv_draw_image(layer, &image, &area);
        }
    }
    return true;
}

#endif
