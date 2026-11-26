#ifndef AIRGREP_RADAR_RECOVERY_DISK_H
#define AIRGREP_RADAR_RECOVERY_DISK_H

enum { RECOVERY_DISK_STRIPS = 16 };

/* Clear the square A8 buffer only where it will be drawn. Rectangles are inclusive buffer coordinates. */
static int32_t recovery_clear_disk(lv_draw_buf_t * mask, int32_t extent, lv_area_t strips[RECOVERY_DISK_STRIPS])
{
    int32_t radius = extent + 1, size = 2 * extent + 1, used = 0;
    for(int32_t i = 0; i < RECOVERY_DISK_STRIPS; i++) {
        int32_t top = size * i / RECOVERY_DISK_STRIPS, bottom = size * (i + 1) / RECOVERY_DISK_STRIPS - 1;
        int32_t dy = LV_MAX(0, LV_MAX(top - extent, extent - bottom));
        /* The edge closest to the centre gives the widest part of the circle in this strip. */
        int32_t dx = (int32_t)ceilf(sqrtf((float)(radius * radius - dy * dy)));
        int32_t left = LV_MAX(0, extent - dx) & ~3;
        int32_t right = size - left - 1;
        if(used && strips[used - 1].x1 == left) {
            strips[used - 1].y2 = bottom;
        }
        else {
            strips[used++] = (lv_area_t){left, top, right, bottom};
        }
    }
    size_t stride = mask->header.stride;
    for(int32_t i = 0; i < used; i++) {
        lv_area_t rect = strips[i];
        size_t width = (size_t)lv_area_get_width(&rect);
        if(width == stride) {
            uint8_t * row = mask->data + (size_t)rect.y1 * stride;
            memset(row, 0, width * (size_t)lv_area_get_height(&rect));
        }
        else {
            for(int32_t y = rect.y1; y <= rect.y2; y++) {
                memset(mask->data + (size_t)y * stride + rect.x1, 0, width);
            }
        }
    }
    return used;
}

#endif
