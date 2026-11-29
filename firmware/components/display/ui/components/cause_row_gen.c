#include "cause_row_gen.h"
#include "../airgrep_ui.h"

static void cause_row_divider_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void cause_row_failure_style_text_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void cause_row_caution_style_text_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject);

lv_obj_t * cause_row_create(lv_obj_t * parent, const char * title, const char * value, bool separator)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if AIRGREP_UI_CHECK_COMPILE_TARGET(AIRGREP_UI_TARGET_ALL)
    if (airgrep_ui_check_target(AIRGREP_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(parent);
        lv_obj_set_name_static(lv_obj_0, "cause_row_#");
        lv_obj_set_width(lv_obj_0, lv_pct(100));
        lv_obj_set_height(lv_obj_0, TOUCH);
        lv_obj_set_clickable(lv_obj_0, false);
        lv_obj_set_scrollable(lv_obj_0, false);
        lv_obj_set_style_pad_left(lv_obj_0, P16, 0);

        lv_obj_remove_theme(lv_obj_0, LV_PART_MAIN);
        lv_obj_t * content = lv_obj_create(lv_obj_0);
        lv_obj_set_name(content, "content");
        lv_obj_set_width(content, lv_pct(100));
        lv_obj_set_height(content, lv_pct(100));
        lv_obj_set_flex_flow(content, LV_FLEX_FLOW_ROW);
        lv_obj_set_clickable(content, false);
        lv_obj_set_scrollable(content, false);
        lv_obj_set_style_flex_main_place(content, LV_FLEX_ALIGN_SPACE_BETWEEN, 0);
        lv_obj_set_style_flex_cross_place(content, LV_FLEX_ALIGN_CENTER, 0);
        lv_obj_set_style_flex_track_place(content, LV_FLEX_ALIGN_CENTER, 0);
        lv_obj_set_style_pad_right(content, P16, 0);
        lv_obj_remove_theme(content, LV_PART_MAIN);
        lv_obj_t * label = lv_label_create(content);
        lv_obj_set_name(label, "label");
        lv_label_set_text(label, title);

        lv_obj_t * failure = lv_label_create(content);
        lv_obj_set_name(failure, "failure");
        lv_label_set_text(failure, value);
        lv_obj_set_hidden(failure, true);
        lv_obj_set_style_text_font(failure, font_title, 0);
        lv_subject_add_observer_obj(color_red, cause_row_failure_style_text_color_binding_cb, failure, NULL);

        lv_obj_t * caution = lv_label_create(content);
        lv_obj_set_name(caution, "caution");
        lv_label_set_text(caution, value);
        lv_obj_set_style_text_font(caution, font_title, 0);
        lv_subject_add_observer_obj(color_yellow, cause_row_caution_style_text_color_binding_cb, caution, NULL);

        lv_obj_t * divider = lv_obj_create(lv_obj_0);
        lv_obj_set_name(divider, "divider");
        lv_obj_set_align(divider, LV_ALIGN_BOTTOM_LEFT);
        lv_obj_set_floating(divider, true);
        lv_obj_set_width(divider, lv_pct(100));
        lv_obj_set_height(divider, HAIRLINE);
        lv_obj_set_hidden(divider, !separator);
        lv_obj_set_clickable(divider, false);
        lv_obj_set_scrollable(divider, false);
        lv_subject_add_observer_obj(color_separator, cause_row_divider_style_bg_color_binding_cb, divider, NULL);
        lv_obj_set_style_bg_opa(divider, LV_OPA_COVER, 0);
        lv_obj_remove_theme(divider, LV_PART_MAIN);

        the_root = lv_obj_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

static void cause_row_divider_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_bg_color(obj, lv_subject_get_color(color_separator), 0);
}

static void cause_row_failure_style_text_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_text_color(obj, lv_subject_get_color(color_red), 0);
}

static void cause_row_caution_style_text_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_text_color(obj, lv_subject_get_color(color_yellow), 0);
}

