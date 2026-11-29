#include "logo_private_gen.h"
#include "airgrep_ui.h"
#include "logo_places.h"
#include "logo_ripple.h"

#define COLOR_GREP lv_color_hex(0xffffff)

static void create_piece(lv_obj_t * logo, const void * image, int32_t x, int32_t y, lv_subject_t * color);
static void create_dot(lv_obj_t * logo, int32_t column, int32_t row);
static void ripple(void * logo, int32_t ms);

void logo_constructor_hook(lv_obj_t * obj)
{
    lv_obj_t * pill = lv_obj_create(obj);
    lv_obj_remove_style_all(pill);
    lv_obj_set_pos(pill, PILL_X, PILL_Y);
    lv_obj_set_size(pill, PILL_WIDTH, PILL_HEIGHT);
    lv_obj_set_style_radius(pill, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(pill, LV_OPA_COVER, 0);
    lv_obj_bind_style_prop(pill, LV_STYLE_BG_COLOR, 0, color_green);

    create_piece(obj, logo_air, AIR_X, AIR_Y, color_label);
    create_piece(obj, logo_grep, GREP_X, GREP_Y, NULL);
    create_piece(obj, logo_plane, PLANE_X, PLANE_Y, color_green);

    ((logo_t *)obj)->first_dot = lv_obj_get_child_count(obj);
    for(int32_t row = 0; row < LOGO_GRID; row++) {
        for(int32_t column = 0; column < LOGO_GRID; column++) {
            if(column != LOGO_PLANE_COLUMN || row != LOGO_PLANE_ROW) {
                create_dot(obj, column, row);
            }
        }
    }

    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, obj);
    lv_anim_set_exec_cb(&anim, ripple);
    lv_anim_set_values(&anim, 0, LOGO_RIPPLE_MS);
    lv_anim_set_duration(&anim, LOGO_RIPPLE_MS);
    lv_anim_set_repeat_count(&anim, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&anim);
}

void logo_destructor_hook(lv_obj_t * obj)
{
    lv_anim_delete(obj, ripple);
}

void logo_event_hook(lv_event_t * e)
{
    LV_UNUSED(e);
}

static void create_piece(lv_obj_t * logo, const void * image, int32_t x, int32_t y, lv_subject_t * color)
{
    lv_obj_t * piece = lv_image_create(logo);
    lv_image_set_src(piece, image);
    lv_obj_set_pos(piece, x, y);
    lv_obj_set_style_image_recolor_opa(piece, LV_OPA_COVER, 0);
    if(color) {
        lv_obj_bind_style_prop(piece, LV_STYLE_IMAGE_RECOLOR, 0, color);
    }
    else {
        lv_obj_set_style_image_recolor(piece, COLOR_GREP, 0);
    }
}

/* A dot carries the time the ring takes to reach it. */
static void create_dot(lv_obj_t * logo, int32_t column, int32_t row)
{
    lv_obj_t * dot = lv_obj_create(logo);
    lv_obj_remove_style_all(dot);
    lv_obj_set_size(dot, DOT_SIZE, DOT_SIZE);
    lv_obj_set_pos(dot, (DOT_FIRST_X + column * DOT_PITCH - DOT_SIZE * 5 + 5) / 10,
                   (DOT_FIRST_Y + row * DOT_PITCH - DOT_SIZE * 5 + 5) / 10);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    lv_obj_set_style_transform_pivot_x(dot, lv_pct(50), 0);
    lv_obj_set_style_transform_pivot_y(dot, lv_pct(50), 0);
    lv_obj_set_user_data(dot, (void *)(intptr_t)logo_ripple_delay_ms(column, row));
}

static void ripple(void * logo, int32_t ms)
{
    lv_color_t rest = lv_subject_get_color(color_logo_dot);
    lv_color_t peak = lv_subject_get_color(color_green);
    for(uint32_t i = ((logo_t *)logo)->first_dot; i < lv_obj_get_child_count(logo); i++) {
        lv_obj_t * dot = lv_obj_get_child(logo, (int32_t)i);
        int32_t since = (ms - (int32_t)(intptr_t)lv_obj_get_user_data(dot) + LOGO_RIPPLE_MS) % LOGO_RIPPLE_MS;
        int32_t swell = logo_ripple_swell_1024(since);
        lv_obj_set_style_transform_scale(dot, LV_SCALE_NONE + (LOGO_PEAK_SCALE_256 - LV_SCALE_NONE) * swell / 1024, 0);
        lv_obj_set_style_bg_color(dot, lv_color_mix(peak, rest, (uint8_t)(swell * 255 / 1024)), 0);
    }
}
