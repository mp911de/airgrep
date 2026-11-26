#ifdef __has_embed
#define RECOVERY_RAYS_AVAILABLE 1
#ifdef __clang__
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc23-extensions"
#endif
static const uint8_t recovery_ray_data[] __attribute__((aligned(4))) = {
#embed "radar_recovery_rays.bin"
};
#ifdef __clang__
#pragma clang diagnostic pop
#endif
_Static_assert(WEDGE_INNER_RADIUS_PX == 32 && RECOVERY_DASH == 8 && RECOVERY_GAP == 6 && RADAR_STROKE_WIDTH_PX == 3,
               "Regenerate the recovery ray data");
#else
#define RECOVERY_RAYS_AVAILABLE 0
#endif

static inline void recovery_combine(uint8_t * dest, uint8_t alpha) {
    if(!*dest || alpha >= LV_OPA_MAX) {
        *dest = alpha;
    } else if(*dest < LV_OPA_MAX) {
        *dest = (uint8_t)(alpha + ((255U - alpha) * *dest + 127) / 255);
    }
}

#if RECOVERY_RAYS_AVAILABLE
static uint32_t recovery_ray_word(const uint8_t * pos) {
    uint32_t word = 0;
    /* The directory and each run in the baked buffer start on a word boundary. */
    memcpy(&word, __builtin_assume_aligned(pos, sizeof(word)), sizeof(word));
    return word;
}

static int32_t recovery_radial_code(float radius) {
    const int32_t q = (int32_t)lroundf((radius - (WEDGE_INNER_RADIUS_PX - 2)) * 1024);
    return (q / (14 * 1024)) * 16384 + q % (14 * 1024);
}

static void recovery_prepared_spoke(recovery_exact_t * cache, int32_t bearing, float begin, float end, bool outward) {
    const int32_t degree = radar_bearing_deg(bearing), oct = degree / 45;
    const int32_t canonical = oct % 2 ? 45 - degree % 45 : degree % 45;
    const int32_t index = (outward ? 0 : 46) + canonical;
    const uint8_t * p = recovery_ray_data + recovery_ray_word(recovery_ray_data + 4 * (size_t)index);
    const uint8_t * limit = recovery_ray_data + recovery_ray_word(recovery_ray_data + 4 * (size_t)(index + 1));
    const int32_t stride = (int32_t)cache->dense->header.stride;
    const int32_t bases[8][3] = {
        {1, stride, 0}, {-stride, -1, -stride - 1}, {stride, -1, -1}, {1, -stride, -stride}, {-1, -stride, -stride - 1},
        {stride, 1, 0}, {-stride, 1, -stride},      {-1, stride, -1}};
    const int32_t col = bases[oct][0], row = bases[oct][1];
    uint8_t * center = cache->dense->data + (size_t)cache->origin * (size_t)(stride + 1) + bases[oct][2];
    const int32_t from = recovery_radial_code(begin - 0.5f), to = recovery_radial_code(end + 0.5f);
    const int32_t phase0 = recovery_radial_code(begin) & 16383;
    while(p < limit) {
        uint32_t run = recovery_ray_word(p);
        p += 4;
        int32_t x = (int32_t)(run & 255U) - 4, y = -(int32_t)((run >> 8) & 255U);
        uint32_t count = run >> 16;
        const int32_t offset = x * col + y * row;
        uint8_t * pixel = center + offset;
        if(outward) {
            for(uint32_t n = 0; n < count; n++, pixel += col) {
                recovery_combine(pixel, p[n]);
            }
            p += (count + 3U) & ~3U;
        } else {
            for(uint32_t n = 0; n < count; n++, pixel += col, p += 4) {
                uint32_t sample = recovery_ray_word(p);
                int32_t radial = (int32_t)(sample & 0x3ffffU);
                if(radial < from || radial > to) {
                    continue;
                }
                int32_t phase = (radial & 16383) - phase0;
                if(phase < -3 * 1024) {
                    phase += 14 * 1024;
                }
                if(phase >= 11 * 1024) {
                    phase -= 14 * 1024;
                }
                const int32_t cap = LV_MAX(LV_MAX(1536 - phase, phase - 6656), 0);
                if(cap >= 2048) {
                    continue;
                }
                uint32_t sq = (sample >> 18) + (uint32_t)(cap * cap) / 1024U;
                if(sq >= 4096) {
                    continue;
                }
                uint8_t alpha = cache->coverage[(sq + 2) / 4];
                if(alpha > LV_OPA_MIN) {
                    recovery_combine(pixel, alpha);
                }
            }
        }
    }
}
#endif
