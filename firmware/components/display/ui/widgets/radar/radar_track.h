#ifndef AIRGREP_RADAR_TRACK_H
#define AIRGREP_RADAR_TRACK_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include "radar_sizes.h"

#define RADAR_TAIL_STEPS 5
#define RADAR_DOT_COUNT 5
#define RADAR_DOT_STEP_S 6

typedef struct {
    float x;
    float y;
} radar_point_t;

typedef struct {
    radar_point_t from;
    radar_point_t to;
    uint8_t step;
} radar_tail_part_t;

uint32_t radar_track_tail(radar_point_t * path, uint32_t count, radar_tail_part_t * parts);

void radar_track_ribbon(uint8_t * data, int stride, int left, int top, int right, int bottom,
                        const radar_tail_part_t * parts, unsigned count);

typedef void (*radar_tail_run_cb_t)(void * user, int32_t x, int32_t y, int32_t length, uint8_t opa);

void radar_track_tail_runs(const radar_tail_part_t * parts, uint32_t count, float width, radar_tail_run_cb_t run,
                           void * user);

uint32_t radar_track_dots(float speed, float track_deg, float turn_dps, radar_point_t * dots);

#ifdef __cplusplus
}
#endif

#endif
