#include "stepper_brightness_gen.h"
#include "../airgrep_ui.h"

static void stepper_brightness_brightness_down_clickable_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void stepper_brightness_brightness_down_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void stepper_brightness_lv_image_0_style_image_recolor_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void stepper_brightness_set_subject_cb(lv_event_t * e);
static void stepper_brightness_lv_obj_1_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void stepper_brightness_lv_obj_2_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void stepper_brightness_lv_obj_3_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void stepper_brightness_lv_obj_4_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void stepper_brightness_lv_obj_5_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void stepper_brightness_lv_obj_6_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void stepper_brightness_lv_obj_7_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void stepper_brightness_lv_obj_8_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void stepper_brightness_lv_obj_9_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void stepper_brightness_lv_obj_10_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void stepper_brightness_neutral_hidden_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void stepper_brightness_neutral_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void stepper_brightness_brightness_up_clickable_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void stepper_brightness_brightness_up_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void stepper_brightness_lv_image_1_style_image_recolor_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void stepper_brightness_set_subject_cb_2(lv_event_t * e);

lv_obj_t * stepper_brightness_create(lv_obj_t * parent)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if AIRGREP_UI_CHECK_COMPILE_TARGET(AIRGREP_UI_TARGET_ALL)
    if (airgrep_ui_check_target(AIRGREP_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(parent);
        lv_obj_set_name_static(lv_obj_0, "stepper_brightness_#");
        lv_obj_set_width(lv_obj_0, LV_SIZE_CONTENT);
        lv_obj_set_height(lv_obj_0, TOUCH);
        lv_obj_set_flex_flow(lv_obj_0, LV_FLEX_FLOW_ROW);
        lv_obj_set_scrollable(lv_obj_0, false);
        lv_obj_set_style_flex_cross_place(lv_obj_0, LV_FLEX_ALIGN_CENTER, 0);
        lv_obj_set_style_flex_track_place(lv_obj_0, LV_FLEX_ALIGN_CENTER, 0);
        lv_obj_set_style_pad_column(lv_obj_0, P8, 0);

        lv_obj_remove_theme(lv_obj_0, LV_PART_MAIN);
        lv_obj_t * brightness_down = lv_obj_create(lv_obj_0);
        lv_obj_set_name(brightness_down, "brightness_down");
        lv_obj_set_width(brightness_down, P44);
        lv_obj_set_height(brightness_down, P44);
        lv_obj_set_ext_click_area(brightness_down, P10);
        lv_subject_add_observer_obj(subject_brightness_step, stepper_brightness_brightness_down_clickable_binding_cb, brightness_down, NULL);
        lv_obj_set_scrollable(brightness_down, false);
        lv_obj_set_style_radius(brightness_down, P22, 0);
        lv_obj_set_style_bg_opa(brightness_down, (255 * 100 / 100), 0);
        lv_subject_add_observer_obj(color_control, stepper_brightness_brightness_down_style_bg_color_binding_cb, brightness_down, NULL);
        lv_obj_remove_theme(brightness_down, LV_PART_MAIN);
        lv_obj_add_style(brightness_down, &style_pressed, LV_STATE_PRESSED);
        lv_obj_t * lv_image_0 = lv_image_create(brightness_down);
        lv_image_set_src(lv_image_0, icon_stepper_minus);
        lv_obj_set_align(lv_image_0, LV_ALIGN_CENTER);
        lv_subject_add_observer_obj(subject_brightness_step, stepper_brightness_lv_image_0_style_image_recolor_binding_cb, lv_image_0, NULL);
        lv_subject_add_observer_obj(color_grid, stepper_brightness_lv_image_0_style_image_recolor_binding_cb, lv_image_0, NULL);
        lv_subject_add_observer_obj(color_label, stepper_brightness_lv_image_0_style_image_recolor_binding_cb, lv_image_0, NULL);
        lv_obj_set_style_image_recolor_opa(lv_image_0, (255 * 100 / 100), 0);

        lv_obj_add_event_cb(brightness_down, stepper_brightness_set_subject_cb, LV_EVENT_CLICKED, NULL);

        lv_obj_t * level = lv_obj_create(lv_obj_0);
        lv_obj_set_name(level, "level");
        lv_obj_set_width(level, LV_SIZE_CONTENT);
        lv_obj_set_height(level, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(level, LV_FLEX_FLOW_ROW);
        lv_obj_set_scrollable(level, false);
        lv_obj_set_style_flex_cross_place(level, LV_FLEX_ALIGN_CENTER, 0);
        lv_obj_set_style_pad_column(level, P3, 0);
        lv_obj_remove_theme(level, LV_PART_MAIN);
        lv_obj_t * lv_obj_1 = lv_obj_create(level);
        lv_obj_set_width(lv_obj_1, P9);
        lv_obj_set_height(lv_obj_1, P24);
        lv_obj_set_style_radius(lv_obj_1, P5, 0);
        lv_obj_set_style_bg_opa(lv_obj_1, (255 * 100 / 100), 0);
        lv_subject_add_observer_obj(subject_brightness_step, stepper_brightness_lv_obj_1_style_bg_color_binding_cb, lv_obj_1, NULL);
        lv_subject_add_observer_obj(color_control, stepper_brightness_lv_obj_1_style_bg_color_binding_cb, lv_obj_1, NULL);
        lv_subject_add_observer_obj(color_label, stepper_brightness_lv_obj_1_style_bg_color_binding_cb, lv_obj_1, NULL);
        lv_obj_remove_theme(lv_obj_1, LV_PART_MAIN);

        lv_obj_t * lv_obj_2 = lv_obj_create(level);
        lv_obj_set_width(lv_obj_2, P9);
        lv_obj_set_height(lv_obj_2, P24);
        lv_obj_set_style_radius(lv_obj_2, P5, 0);
        lv_obj_set_style_bg_opa(lv_obj_2, (255 * 100 / 100), 0);
        lv_subject_add_observer_obj(subject_brightness_step, stepper_brightness_lv_obj_2_style_bg_color_binding_cb, lv_obj_2, NULL);
        lv_subject_add_observer_obj(color_control, stepper_brightness_lv_obj_2_style_bg_color_binding_cb, lv_obj_2, NULL);
        lv_subject_add_observer_obj(color_label, stepper_brightness_lv_obj_2_style_bg_color_binding_cb, lv_obj_2, NULL);
        lv_obj_remove_theme(lv_obj_2, LV_PART_MAIN);

        lv_obj_t * lv_obj_3 = lv_obj_create(level);
        lv_obj_set_width(lv_obj_3, P9);
        lv_obj_set_height(lv_obj_3, P24);
        lv_obj_set_style_radius(lv_obj_3, P5, 0);
        lv_obj_set_style_bg_opa(lv_obj_3, (255 * 100 / 100), 0);
        lv_subject_add_observer_obj(subject_brightness_step, stepper_brightness_lv_obj_3_style_bg_color_binding_cb, lv_obj_3, NULL);
        lv_subject_add_observer_obj(color_control, stepper_brightness_lv_obj_3_style_bg_color_binding_cb, lv_obj_3, NULL);
        lv_subject_add_observer_obj(color_label, stepper_brightness_lv_obj_3_style_bg_color_binding_cb, lv_obj_3, NULL);
        lv_obj_remove_theme(lv_obj_3, LV_PART_MAIN);

        lv_obj_t * lv_obj_4 = lv_obj_create(level);
        lv_obj_set_width(lv_obj_4, P9);
        lv_obj_set_height(lv_obj_4, P24);
        lv_obj_set_style_radius(lv_obj_4, P5, 0);
        lv_obj_set_style_bg_opa(lv_obj_4, (255 * 100 / 100), 0);
        lv_subject_add_observer_obj(subject_brightness_step, stepper_brightness_lv_obj_4_style_bg_color_binding_cb, lv_obj_4, NULL);
        lv_subject_add_observer_obj(color_control, stepper_brightness_lv_obj_4_style_bg_color_binding_cb, lv_obj_4, NULL);
        lv_subject_add_observer_obj(color_label, stepper_brightness_lv_obj_4_style_bg_color_binding_cb, lv_obj_4, NULL);
        lv_obj_remove_theme(lv_obj_4, LV_PART_MAIN);

        lv_obj_t * fifth = lv_obj_create(level);
        lv_obj_set_name(fifth, "fifth");
        lv_obj_set_width(fifth, P9);
        lv_obj_set_height(fifth, P24 + P9 + P9);
        lv_obj_set_scrollable(fifth, false);
        lv_obj_remove_theme(fifth, LV_PART_MAIN);
        lv_obj_t * lv_obj_5 = lv_obj_create(fifth);
        lv_obj_set_align(lv_obj_5, LV_ALIGN_CENTER);
        lv_obj_set_width(lv_obj_5, P9);
        lv_obj_set_height(lv_obj_5, P24);
        lv_obj_set_style_radius(lv_obj_5, P5, 0);
        lv_obj_set_style_bg_opa(lv_obj_5, (255 * 100 / 100), 0);
        lv_subject_add_observer_obj(subject_brightness_step, stepper_brightness_lv_obj_5_style_bg_color_binding_cb, lv_obj_5, NULL);
        lv_subject_add_observer_obj(color_control, stepper_brightness_lv_obj_5_style_bg_color_binding_cb, lv_obj_5, NULL);
        lv_subject_add_observer_obj(color_label, stepper_brightness_lv_obj_5_style_bg_color_binding_cb, lv_obj_5, NULL);
        lv_obj_remove_theme(lv_obj_5, LV_PART_MAIN);

        lv_obj_t * neutral = lv_obj_create(fifth);
        lv_obj_set_name(neutral, "neutral");
        lv_obj_set_align(neutral, LV_ALIGN_BOTTOM_MID);
        lv_obj_set_width(neutral, P5);
        lv_obj_set_height(neutral, P5);
        lv_subject_add_observer_obj(subject_brightness_automatic, stepper_brightness_neutral_hidden_binding_cb, neutral, NULL);
        lv_obj_set_style_radius(neutral, P3, 0);
        lv_obj_set_style_bg_opa(neutral, (255 * 100 / 100), 0);
        lv_subject_add_observer_obj(color_label_2, stepper_brightness_neutral_style_bg_color_binding_cb, neutral, NULL);
        lv_obj_remove_theme(neutral, LV_PART_MAIN);

        lv_obj_t * lv_obj_6 = lv_obj_create(level);
        lv_obj_set_width(lv_obj_6, P9);
        lv_obj_set_height(lv_obj_6, P24);
        lv_obj_set_style_radius(lv_obj_6, P5, 0);
        lv_obj_set_style_bg_opa(lv_obj_6, (255 * 100 / 100), 0);
        lv_subject_add_observer_obj(subject_brightness_step, stepper_brightness_lv_obj_6_style_bg_color_binding_cb, lv_obj_6, NULL);
        lv_subject_add_observer_obj(color_control, stepper_brightness_lv_obj_6_style_bg_color_binding_cb, lv_obj_6, NULL);
        lv_subject_add_observer_obj(color_label, stepper_brightness_lv_obj_6_style_bg_color_binding_cb, lv_obj_6, NULL);
        lv_obj_remove_theme(lv_obj_6, LV_PART_MAIN);

        lv_obj_t * lv_obj_7 = lv_obj_create(level);
        lv_obj_set_width(lv_obj_7, P9);
        lv_obj_set_height(lv_obj_7, P24);
        lv_obj_set_style_radius(lv_obj_7, P5, 0);
        lv_obj_set_style_bg_opa(lv_obj_7, (255 * 100 / 100), 0);
        lv_subject_add_observer_obj(subject_brightness_step, stepper_brightness_lv_obj_7_style_bg_color_binding_cb, lv_obj_7, NULL);
        lv_subject_add_observer_obj(color_control, stepper_brightness_lv_obj_7_style_bg_color_binding_cb, lv_obj_7, NULL);
        lv_subject_add_observer_obj(color_label, stepper_brightness_lv_obj_7_style_bg_color_binding_cb, lv_obj_7, NULL);
        lv_obj_remove_theme(lv_obj_7, LV_PART_MAIN);

        lv_obj_t * lv_obj_8 = lv_obj_create(level);
        lv_obj_set_width(lv_obj_8, P9);
        lv_obj_set_height(lv_obj_8, P24);
        lv_obj_set_style_radius(lv_obj_8, P5, 0);
        lv_obj_set_style_bg_opa(lv_obj_8, (255 * 100 / 100), 0);
        lv_subject_add_observer_obj(subject_brightness_step, stepper_brightness_lv_obj_8_style_bg_color_binding_cb, lv_obj_8, NULL);
        lv_subject_add_observer_obj(color_control, stepper_brightness_lv_obj_8_style_bg_color_binding_cb, lv_obj_8, NULL);
        lv_subject_add_observer_obj(color_label, stepper_brightness_lv_obj_8_style_bg_color_binding_cb, lv_obj_8, NULL);
        lv_obj_remove_theme(lv_obj_8, LV_PART_MAIN);

        lv_obj_t * lv_obj_9 = lv_obj_create(level);
        lv_obj_set_width(lv_obj_9, P9);
        lv_obj_set_height(lv_obj_9, P24);
        lv_obj_set_style_radius(lv_obj_9, P5, 0);
        lv_obj_set_style_bg_opa(lv_obj_9, (255 * 100 / 100), 0);
        lv_subject_add_observer_obj(subject_brightness_step, stepper_brightness_lv_obj_9_style_bg_color_binding_cb, lv_obj_9, NULL);
        lv_subject_add_observer_obj(color_control, stepper_brightness_lv_obj_9_style_bg_color_binding_cb, lv_obj_9, NULL);
        lv_subject_add_observer_obj(color_label, stepper_brightness_lv_obj_9_style_bg_color_binding_cb, lv_obj_9, NULL);
        lv_obj_remove_theme(lv_obj_9, LV_PART_MAIN);

        lv_obj_t * lv_obj_10 = lv_obj_create(level);
        lv_obj_set_width(lv_obj_10, P9);
        lv_obj_set_height(lv_obj_10, P24);
        lv_obj_set_style_radius(lv_obj_10, P5, 0);
        lv_obj_set_style_bg_opa(lv_obj_10, (255 * 100 / 100), 0);
        lv_subject_add_observer_obj(subject_brightness_step, stepper_brightness_lv_obj_10_style_bg_color_binding_cb, lv_obj_10, NULL);
        lv_subject_add_observer_obj(color_control, stepper_brightness_lv_obj_10_style_bg_color_binding_cb, lv_obj_10, NULL);
        lv_subject_add_observer_obj(color_label, stepper_brightness_lv_obj_10_style_bg_color_binding_cb, lv_obj_10, NULL);
        lv_obj_remove_theme(lv_obj_10, LV_PART_MAIN);

        lv_obj_t * brightness_up = lv_obj_create(lv_obj_0);
        lv_obj_set_name(brightness_up, "brightness_up");
        lv_obj_set_width(brightness_up, P44);
        lv_obj_set_height(brightness_up, P44);
        lv_obj_set_ext_click_area(brightness_up, P10);
        lv_subject_add_observer_obj(subject_brightness_step, stepper_brightness_brightness_up_clickable_binding_cb, brightness_up, NULL);
        lv_obj_set_scrollable(brightness_up, false);
        lv_obj_set_style_radius(brightness_up, P22, 0);
        lv_obj_set_style_bg_opa(brightness_up, (255 * 100 / 100), 0);
        lv_subject_add_observer_obj(color_control, stepper_brightness_brightness_up_style_bg_color_binding_cb, brightness_up, NULL);
        lv_obj_remove_theme(brightness_up, LV_PART_MAIN);
        lv_obj_add_style(brightness_up, &style_pressed, LV_STATE_PRESSED);
        lv_obj_t * lv_image_1 = lv_image_create(brightness_up);
        lv_image_set_src(lv_image_1, icon_stepper_plus);
        lv_obj_set_align(lv_image_1, LV_ALIGN_CENTER);
        lv_subject_add_observer_obj(subject_brightness_step, stepper_brightness_lv_image_1_style_image_recolor_binding_cb, lv_image_1, NULL);
        lv_subject_add_observer_obj(color_grid, stepper_brightness_lv_image_1_style_image_recolor_binding_cb, lv_image_1, NULL);
        lv_subject_add_observer_obj(color_label, stepper_brightness_lv_image_1_style_image_recolor_binding_cb, lv_image_1, NULL);
        lv_obj_set_style_image_recolor_opa(lv_image_1, (255 * 100 / 100), 0);

        lv_obj_add_event_cb(brightness_up, stepper_brightness_set_subject_cb_2, LV_EVENT_CLICKED, NULL);

        the_root = lv_obj_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

static void stepper_brightness_brightness_down_clickable_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_clickable(obj, lv_subject_get_int(subject_brightness_step) != 1);
}

static void stepper_brightness_brightness_down_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_bg_color(obj, lv_subject_get_color(color_control), 0);
}

static void stepper_brightness_lv_image_0_style_image_recolor_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_image_recolor(obj, lv_subject_get_int(subject_brightness_step) == 1 ? lv_subject_get_color(color_grid) : lv_subject_get_color(color_label), 0);
}

static void stepper_brightness_set_subject_cb(lv_event_t * e)
{
    LV_UNUSED(e);
    lv_subject_set_int(subject_brightness_step, lv_subject_get_int(subject_brightness_step) - 1);
}

static void stepper_brightness_lv_obj_1_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_bg_color(obj, lv_subject_get_int(subject_brightness_step) < 1 ? lv_subject_get_color(color_control) : lv_subject_get_color(color_label), 0);
}

static void stepper_brightness_lv_obj_2_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_bg_color(obj, lv_subject_get_int(subject_brightness_step) < 2 ? lv_subject_get_color(color_control) : lv_subject_get_color(color_label), 0);
}

static void stepper_brightness_lv_obj_3_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_bg_color(obj, lv_subject_get_int(subject_brightness_step) < 3 ? lv_subject_get_color(color_control) : lv_subject_get_color(color_label), 0);
}

static void stepper_brightness_lv_obj_4_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_bg_color(obj, lv_subject_get_int(subject_brightness_step) < 4 ? lv_subject_get_color(color_control) : lv_subject_get_color(color_label), 0);
}

static void stepper_brightness_lv_obj_5_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_bg_color(obj, lv_subject_get_int(subject_brightness_step) < 5 ? lv_subject_get_color(color_control) : lv_subject_get_color(color_label), 0);
}

static void stepper_brightness_lv_obj_6_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_bg_color(obj, lv_subject_get_int(subject_brightness_step) < 6 ? lv_subject_get_color(color_control) : lv_subject_get_color(color_label), 0);
}

static void stepper_brightness_lv_obj_7_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_bg_color(obj, lv_subject_get_int(subject_brightness_step) < 7 ? lv_subject_get_color(color_control) : lv_subject_get_color(color_label), 0);
}

static void stepper_brightness_lv_obj_8_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_bg_color(obj, lv_subject_get_int(subject_brightness_step) < 8 ? lv_subject_get_color(color_control) : lv_subject_get_color(color_label), 0);
}

static void stepper_brightness_lv_obj_9_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_bg_color(obj, lv_subject_get_int(subject_brightness_step) < 9 ? lv_subject_get_color(color_control) : lv_subject_get_color(color_label), 0);
}

static void stepper_brightness_lv_obj_10_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_bg_color(obj, lv_subject_get_int(subject_brightness_step) < 10 ? lv_subject_get_color(color_control) : lv_subject_get_color(color_label), 0);
}

static void stepper_brightness_neutral_hidden_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_hidden(obj, lv_subject_get_int(subject_brightness_automatic) == 0);
}

static void stepper_brightness_neutral_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_bg_color(obj, lv_subject_get_color(color_label_2), 0);
}

static void stepper_brightness_brightness_up_clickable_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_clickable(obj, lv_subject_get_int(subject_brightness_step) != 10);
}

static void stepper_brightness_brightness_up_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_bg_color(obj, lv_subject_get_color(color_control), 0);
}

static void stepper_brightness_lv_image_1_style_image_recolor_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_image_recolor(obj, lv_subject_get_int(subject_brightness_step) == 10 ? lv_subject_get_color(color_grid) : lv_subject_get_color(color_label), 0);
}

static void stepper_brightness_set_subject_cb_2(lv_event_t * e)
{
    LV_UNUSED(e);
    lv_subject_set_int(subject_brightness_step, lv_subject_get_int(subject_brightness_step) + 1);
}

