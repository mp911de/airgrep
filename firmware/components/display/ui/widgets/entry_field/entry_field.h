#ifndef LVGL_PRO_ENTRY_FIELD_H
#define LVGL_PRO_ENTRY_FIELD_H

#ifdef __cplusplus
extern "C" {
#endif

#include "entry_field_gen.h"

void entry_field_set(lv_obj_t * field, uint32_t places, const char * text, bool stored);

void entry_field_set_point(lv_obj_t * field, uint32_t before);

void entry_field_set_locked(lv_obj_t * field, bool locked);

#define ENTRY_FIELD_USER_DATA uint32_t point_before; lv_obj_t * point; bool locked;

void entry_field_constructor_hook(lv_obj_t * obj);
void entry_field_destructor_hook(lv_obj_t * obj);
void entry_field_event_hook(lv_event_t * e);

#ifdef __cplusplus
}
#endif

#endif
