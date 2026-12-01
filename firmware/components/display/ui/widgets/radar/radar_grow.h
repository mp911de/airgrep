#ifndef AIRGREP_RADAR_GROW_H
#define AIRGREP_RADAR_GROW_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

void radar_grow(const uint8_t * from, uint32_t width, uint32_t height, uint32_t from_stride, uint8_t * to,
                uint32_t to_stride, uint32_t radius);

#ifdef __cplusplus
}
#endif

#endif
