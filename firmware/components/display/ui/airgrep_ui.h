#ifndef LVGL_PRO_AIRGREP_UI_H
#define LVGL_PRO_AIRGREP_UI_H

#ifdef __cplusplus
extern "C" {
#endif

#include "airgrep_ui_gen.h"

void airgrep_ui_init(const char * asset_path);

/* The user flag of a touch zone: the object takes a tap, and a tap on it clicks. */
#define TOUCH_ZONE_FLAG 0

#ifdef __cplusplus
}
#endif

#endif