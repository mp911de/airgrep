#ifndef LVGL_PRO_RADAR_H
#define LVGL_PRO_RADAR_H

#ifdef __cplusplus
extern "C" {
#endif

#include "radar_gen.h"
#include "radar_bands.h"
#include "radar_sections.h"
#include "display/offset.h"
#include "widgets/traffic_types.h"

#define RADAR_MAX_TARGETS 32
#define RADAR_LABEL_CAPACITY 9

typedef struct {
    const void * symbol;
    conflict_level_t level;
    bool muted;
    bool track_valid;
    int16_t bearing_deg;
    int16_t track_deg;
    int16_t relative_altitude_hundreds_ft;
    bool relative_altitude_unknown;
    traffic_vertical_trend_t vertical_trend;
    float distance_nm;
    bool predicted;
    uint16_t speed_kt;
    float turn_dps;
    uint8_t tail_count;
    display_offset_t tail[DISPLAY_TAIL_SAMPLES];
} radar_target_t;

void radar_set_target_count(lv_obj_t * radar, uint32_t count);
void radar_set_target(lv_obj_t * radar, uint32_t index, const radar_target_t * target);

#define RADAR_SECTION_LEVELS 3

void radar_set_beyond(lv_obj_t * radar, const int16_t * bearings_deg, const conflict_level_t * levels, uint32_t count);

typedef enum {
    RADAR_TAPE_SPEED,
    RADAR_TAPE_ALTITUDE,
} radar_tape_t;

void radar_set_track_bands(lv_obj_t * radar, const radar_track_band_t * bands, uint32_t count);

bool radar_warm_recovery_next(lv_obj_t * radar);

void radar_set_tape(lv_obj_t * radar, radar_tape_t tape, const radar_tape_band_t * bands, uint32_t count);

#define RADAR_USER_DATA \
    radar_target_t targets[RADAR_MAX_TARGETS]; \
    char labels[RADAR_MAX_TARGETS][RADAR_LABEL_CAPACITY]; \
    uint32_t target_count; \
    radar_section_t sections[RADAR_SECTION_LEVELS][RADAR_MAX_SECTIONS]; \
    uint32_t section_counts[RADAR_SECTION_LEVELS]; \
    char inner_label[RADAR_LABEL_CAPACITY]; \
    char outer_label[RADAR_LABEL_CAPACITY]; \
    radar_track_bands_t track_bands; \
    radar_tape_band_t tapes[2][RADAR_MAX_BANDS]; \
    uint32_t tape_counts[2]; \
    lv_draw_buf_t * grid_mask; \
    struct radar_grid_cache * sparse_grid; \
    struct recovery_sectors * recovery_sectors; \
    void * recovery_exact; \
    int32_t grid_label_width; \
    lv_opa_t grid_opacity;

void radar_constructor_hook(lv_obj_t * obj);
void radar_destructor_hook(lv_obj_t * obj);
void radar_event_hook(lv_event_t * e);

#ifdef __cplusplus
}
#endif

#endif
