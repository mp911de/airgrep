#ifndef AIRGREP_RADAR_BANDS_H
#define AIRGREP_RADAR_BANDS_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include "radar_track.h"

#define RADAR_MAX_BANDS 32

static inline int32_t radar_bearing_deg(int32_t degrees)
{
    return (degrees % 360 + 360) % 360;
}
#define RADAR_MAX_WEDGES (2 * RADAR_MAX_BANDS)

typedef enum {
    RADAR_BAND_NONE = 0,
    RADAR_BAND_PREVENTIVE = 1,
    RADAR_BAND_CORRECTIVE = 2,
    RADAR_BAND_WARNING = 3,
    RADAR_BAND_RECOVERY = 4,
} radar_band_level_t;

typedef struct {
    float from_deg;
    float to_deg;
    radar_band_level_t level;
} radar_track_band_t;

typedef struct {
    float from_fraction;
    float to_fraction;
    radar_band_level_t level;
} radar_tape_band_t;

typedef struct {
    int16_t start_deg;
    int16_t sweep_deg;
    radar_band_level_t level;
} radar_wedge_t;

typedef struct {
    int16_t deg;
    radar_band_level_t level;
} radar_limit_t;

typedef struct {
    radar_wedge_t wedges[RADAR_MAX_WEDGES];
    uint32_t wedge_count;
    radar_limit_t limits[RADAR_MAX_WEDGES];
    uint32_t limit_count;
} radar_track_bands_t;

typedef struct {
    int16_t y;
    int16_t height;
    radar_band_level_t level;
} radar_stretch_t;

void radar_bands_track(const radar_track_band_t * bands, uint32_t count, radar_track_bands_t * found);

uint32_t radar_bands_tape(const radar_tape_band_t * bands, uint32_t count, int32_t height, radar_stretch_t * stretches);

float radar_bands_edge_length(const radar_wedge_t * wedge, int32_t inner, int32_t outer);

radar_point_t radar_bands_edge(const radar_wedge_t * wedge, int32_t inner, int32_t outer, float along);

#ifdef __cplusplus
}
#endif

#endif
