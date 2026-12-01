#ifndef AIRGREP_RADAR_SECTIONS_H
#define AIRGREP_RADAR_SECTIONS_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#define RADAR_SECTOR_WIDTH_DEG 20
#define RADAR_MIN_SECTOR_GAP_DEG 15
#define RADAR_MAX_SECTIONS (360 / (RADAR_SECTOR_WIDTH_DEG + RADAR_MIN_SECTOR_GAP_DEG))

typedef struct {
    int16_t start_deg;
    int16_t sweep_deg;
} radar_section_t;

uint32_t radar_sections(int16_t * bearings_deg, uint32_t count, radar_section_t * sections);

#ifdef __cplusplus
}
#endif

#endif
