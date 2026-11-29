/* The ripple of the startup logo: a ring leaves the plane, and each dot of the grid swells and turns green as it
 * passes. The airgrep Utility plays the same ripple on its icon in the Dock. */
#ifndef AIRGREP_LOGO_RIPPLE_H
#define AIRGREP_LOGO_RIPPLE_H

#include <math.h>
#include <stdint.h>

/* Four by four dots, the plane in the place of one. */
#define LOGO_GRID 4
#define LOGO_PLANE_COLUMN 2
#define LOGO_PLANE_ROW 1

#define LOGO_RIPPLE_MS 2600
#define LOGO_RIPPLE_STEP_MS 200
#define LOGO_RIPPLE_JITTER_MS 90
#define LOGO_PEAK_PHASE_1024 143
#define LOGO_REST_PHASE_1024 369
#define LOGO_PEAK_SCALE_256 358

/* The time the ring takes to reach a dot. The offset comes from its place, not from a random number, so every start
 * looks the same. */
static inline int32_t logo_ripple_delay_ms(int32_t column, int32_t row)
{
    float distance = hypotf((float)(column - LOGO_PLANE_COLUMN), (float)(row - LOGO_PLANE_ROW));
    int32_t loose = (column * 7 + row * 13) % 5 * LOGO_RIPPLE_JITTER_MS / 2 - LOGO_RIPPLE_JITTER_MS;
    return (int32_t)lroundf(distance * LOGO_RIPPLE_STEP_MS) + loose;
}

static inline int32_t logo_ripple_smoothstep_1024(int32_t share)
{
    return share * share / 1024 * (3 * 1024 - 2 * share) / 1024;
}

/* How far a dot is swollen, from 0 at rest to 1024 at its peak, a time within one round after the ring reached it. */
static inline int32_t logo_ripple_swell_1024(int32_t since_ms)
{
    int32_t share = since_ms * 1024 / LOGO_RIPPLE_MS;
    if(share < LOGO_PEAK_PHASE_1024) {
        return logo_ripple_smoothstep_1024(share * 1024 / LOGO_PEAK_PHASE_1024);
    }
    if(share < LOGO_REST_PHASE_1024) {
        return 1024 - logo_ripple_smoothstep_1024((share - LOGO_PEAK_PHASE_1024) * 1024 /
                                                  (LOGO_REST_PHASE_1024 - LOGO_PEAK_PHASE_1024));
    }
    return 0;
}

#endif
