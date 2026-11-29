#ifndef AIRGREP_RADAR_RECOVERY_H
#define AIRGREP_RADAR_RECOVERY_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl.h"
#include "radar_bands.h"

/* The dashed outline of the recovery Bands, kept for one outer radius. */
struct recovery_sectors;

bool radar_recovery_draw(struct recovery_sectors ** owner, lv_layer_t * layer, const radar_track_bands_t * bands,
                         lv_point_t center, int32_t outer, lv_color_t color);
/* True means that another spoke remains. */
bool radar_recovery_warm_next(struct recovery_sectors ** owner, int32_t radius);
void radar_recovery_release(struct recovery_sectors ** owner);

#ifdef __cplusplus
}
#endif

#endif
