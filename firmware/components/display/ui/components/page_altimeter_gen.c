#include "page_altimeter_gen.h"
#include "../airgrep_ui.h"

static void page_altimeter_lv_label_0_text_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void page_altimeter_lv_label_0_style_text_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void page_altimeter_modes_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void page_altimeter_qnh_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void page_altimeter_qnh_style_bg_opa_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void page_altimeter_set_subject_cb(lv_event_t * e);
static void page_altimeter_qfe_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void page_altimeter_qfe_style_bg_opa_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void page_altimeter_set_subject_cb_2(lv_event_t * e);
static void page_altimeter_std_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void page_altimeter_std_style_bg_opa_binding_cb(lv_observer_t * observer, lv_subject_t * subject);
static void page_altimeter_set_subject_cb_3(lv_event_t * e);
static void page_altimeter_suggestions_style_text_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject);

lv_obj_t * page_altimeter_create(lv_obj_t * parent)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if AIRGREP_UI_CHECK_COMPILE_TARGET(AIRGREP_UI_TARGET_ALL)
    if (airgrep_ui_check_target(AIRGREP_UI_TARGET_ALL)) {
        lv_obj_t * page_0 = page_create(parent, 10);
        lv_obj_set_name_static(page_0, "page_altimeter_#");

        lv_obj_t * nav_bar_0 = nav_bar_create(page_0, "altimeter", 10, 1);
        lv_obj_t * nav_bar_0_trailing = nav_bar_get_trailing(nav_bar_0);
        if (nav_bar_0_trailing) {
        lv_obj_t * field = entry_field_create(nav_bar_0_trailing);
        lv_obj_set_name(field, "field");

        lv_obj_t * unit = lv_obj_create(nav_bar_0_trailing);
        lv_obj_set_name(unit, "unit");
        lv_obj_set_width(unit, LV_SIZE_CONTENT);
        lv_obj_set_height(unit, TOUCH);
        lv_obj_set_flex_flow(unit, LV_FLEX_FLOW_ROW);
        lv_obj_set_clickable(unit, true);
        lv_obj_set_scrollable(unit, false);
        lv_obj_set_style_flex_cross_place(unit, LV_FLEX_ALIGN_CENTER, 0);
        lv_obj_set_style_flex_track_place(unit, LV_FLEX_ALIGN_CENTER, 0);
        lv_obj_remove_theme(unit, LV_PART_MAIN);
        lv_obj_t * lv_label_0 = lv_label_create(unit);
        lv_subject_add_observer_obj(subject_pressure_unit, page_altimeter_lv_label_0_text_binding_cb, lv_label_0, NULL);
        lv_obj_set_style_text_font(lv_label_0, font_title, 0);
        lv_subject_add_observer_obj(color_tint, page_altimeter_lv_label_0_style_text_color_binding_cb, lv_label_0, NULL);

        } else {
        LV_LOG_WARN("`trailing` slot of `nav_bar_0` doesn't exist");
        }

        lv_obj_t * keys = keyboard_create(page_0);
        lv_obj_set_name(keys, "keys");
        keyboard_set_layout(keys, "digits");

        lv_obj_t * beside = lv_obj_create(page_0);
        lv_obj_set_name(beside, "beside");
        lv_obj_set_floating(beside, true);
        lv_obj_set_clickable(beside, false);
        lv_obj_set_scrollable(beside, false);
        lv_obj_remove_theme(beside, LV_PART_MAIN);
        lv_obj_t * modes = lv_obj_create(beside);
        lv_obj_set_name(modes, "modes");
        lv_obj_set_width(modes, lv_pct(100));
        lv_obj_set_height(modes, LV_SIZE_CONTENT);
        lv_obj_set_align(modes, LV_ALIGN_TOP_MID);
        lv_obj_set_y(modes, (P72 - P44 - P3 - P3) / 2);
        lv_obj_set_flex_flow(modes, LV_FLEX_FLOW_ROW);
        lv_obj_set_scrollable(modes, false);
        lv_obj_set_style_pad_all(modes, P3, 0);
        lv_obj_set_style_radius(modes, RADIUS, 0);
        lv_subject_add_observer_obj(color_control, page_altimeter_modes_style_bg_color_binding_cb, modes, NULL);
        lv_obj_set_style_bg_opa(modes, (255 * 100 / 100), 0);
        lv_obj_set_style_text_font(modes, font_label, 0);

        lv_obj_remove_theme(modes, LV_PART_MAIN);
        lv_obj_t * qnh = lv_obj_create(modes);
        lv_obj_set_name(qnh, "qnh");
        lv_obj_set_height(qnh, P44);
        lv_obj_set_flex_grow(qnh, 1);
        lv_obj_set_flex_flow(qnh, LV_FLEX_FLOW_ROW);
        lv_obj_set_clickable(qnh, true);
        lv_obj_set_scrollable(qnh, false);
        lv_obj_set_style_flex_main_place(qnh, LV_FLEX_ALIGN_CENTER, 0);
        lv_obj_set_style_flex_cross_place(qnh, LV_FLEX_ALIGN_CENTER, 0);
        lv_obj_set_style_flex_track_place(qnh, LV_FLEX_ALIGN_CENTER, 0);
        lv_obj_set_style_radius(qnh, P9, 0);
        lv_subject_add_observer_obj(color_surface, page_altimeter_qnh_style_bg_color_binding_cb, qnh, NULL);
        lv_subject_add_observer_obj(subject_altimeter_mode, page_altimeter_qnh_style_bg_opa_binding_cb, qnh, NULL);
        lv_obj_remove_theme(qnh, LV_PART_MAIN);
        lv_obj_t * lv_label_1 = lv_label_create(qnh);
        lv_label_set_text(lv_label_1, "QNH");

        lv_obj_add_event_cb(qnh, page_altimeter_set_subject_cb, LV_EVENT_CLICKED, NULL);

        lv_obj_t * qfe = lv_obj_create(modes);
        lv_obj_set_name(qfe, "qfe");
        lv_obj_set_height(qfe, P44);
        lv_obj_set_flex_grow(qfe, 1);
        lv_obj_set_flex_flow(qfe, LV_FLEX_FLOW_ROW);
        lv_obj_set_clickable(qfe, true);
        lv_obj_set_scrollable(qfe, false);
        lv_obj_set_style_flex_main_place(qfe, LV_FLEX_ALIGN_CENTER, 0);
        lv_obj_set_style_flex_cross_place(qfe, LV_FLEX_ALIGN_CENTER, 0);
        lv_obj_set_style_flex_track_place(qfe, LV_FLEX_ALIGN_CENTER, 0);
        lv_obj_set_style_radius(qfe, P9, 0);
        lv_subject_add_observer_obj(color_surface, page_altimeter_qfe_style_bg_color_binding_cb, qfe, NULL);
        lv_subject_add_observer_obj(subject_altimeter_mode, page_altimeter_qfe_style_bg_opa_binding_cb, qfe, NULL);
        lv_obj_remove_theme(qfe, LV_PART_MAIN);
        lv_obj_t * lv_label_2 = lv_label_create(qfe);
        lv_label_set_text(lv_label_2, "QFE");

        lv_obj_add_event_cb(qfe, page_altimeter_set_subject_cb_2, LV_EVENT_CLICKED, NULL);

        lv_obj_t * std = lv_obj_create(modes);
        lv_obj_set_name(std, "std");
        lv_obj_set_height(std, P44);
        lv_obj_set_flex_grow(std, 1);
        lv_obj_set_flex_flow(std, LV_FLEX_FLOW_ROW);
        lv_obj_set_clickable(std, true);
        lv_obj_set_scrollable(std, false);
        lv_obj_set_style_flex_main_place(std, LV_FLEX_ALIGN_CENTER, 0);
        lv_obj_set_style_flex_cross_place(std, LV_FLEX_ALIGN_CENTER, 0);
        lv_obj_set_style_flex_track_place(std, LV_FLEX_ALIGN_CENTER, 0);
        lv_obj_set_style_radius(std, P9, 0);
        lv_subject_add_observer_obj(color_surface, page_altimeter_std_style_bg_color_binding_cb, std, NULL);
        lv_subject_add_observer_obj(subject_altimeter_mode, page_altimeter_std_style_bg_opa_binding_cb, std, NULL);
        lv_obj_remove_theme(std, LV_PART_MAIN);
        lv_obj_t * lv_label_3 = lv_label_create(std);
        lv_label_set_text(lv_label_3, "STD");

        lv_obj_add_event_cb(std, page_altimeter_set_subject_cb_3, LV_EVENT_CLICKED, NULL);

        lv_obj_t * suggestions = lv_obj_create(beside);
        lv_obj_set_name(suggestions, "suggestions");
        lv_obj_set_width(suggestions, lv_pct(100));
        lv_obj_set_height(suggestions, TOUCH);
        lv_obj_set_y(suggestions, P72);
        lv_obj_set_flex_flow(suggestions, LV_FLEX_FLOW_ROW);
        lv_obj_set_clickable(suggestions, false);
        lv_obj_set_scrollable(suggestions, false);
        lv_obj_set_style_pad_hor(suggestions, P3, 0);
        lv_obj_set_style_text_font(suggestions, font_small, 0);
        lv_subject_add_observer_obj(color_label_2, page_altimeter_suggestions_style_text_color_binding_cb, suggestions, NULL);
        lv_obj_remove_theme(suggestions, LV_PART_MAIN);
        lv_obj_t * suggest_qnh = lv_obj_create(suggestions);
        lv_obj_set_name(suggest_qnh, "suggest_qnh");
        lv_obj_set_height(suggest_qnh, lv_pct(100));
        lv_obj_set_flex_grow(suggest_qnh, 1);
        lv_obj_set_flex_flow(suggest_qnh, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_clickable(suggest_qnh, true);
        lv_obj_set_scrollable(suggest_qnh, false);
        lv_obj_set_style_flex_cross_place(suggest_qnh, LV_FLEX_ALIGN_CENTER, 0);
        lv_obj_set_style_flex_track_place(suggest_qnh, LV_FLEX_ALIGN_CENTER, 0);
        lv_obj_remove_theme(suggest_qnh, LV_PART_MAIN);
        lv_obj_t * lv_obj_0 = lv_obj_create(suggest_qnh);
        lv_obj_set_width(lv_obj_0, LV_SIZE_CONTENT);
        lv_obj_set_height(lv_obj_0, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(lv_obj_0, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_clickable(lv_obj_0, false);
        lv_obj_set_scrollable(lv_obj_0, false);
        lv_obj_set_style_flex_cross_place(lv_obj_0, LV_FLEX_ALIGN_END, 0);
        lv_obj_set_style_translate_y(lv_obj_0, SUGGESTION_Y, 0);
        lv_obj_remove_theme(lv_obj_0, LV_PART_MAIN);
        lv_obj_t * reading_0 = lv_label_create(lv_obj_0);
        lv_obj_set_name(reading_0, "reading");

        lv_obj_t * setting_0 = lv_label_create(lv_obj_0);
        lv_obj_set_name(setting_0, "setting");

        lv_obj_t * suggest_qfe = lv_obj_create(suggestions);
        lv_obj_set_name(suggest_qfe, "suggest_qfe");
        lv_obj_set_height(suggest_qfe, lv_pct(100));
        lv_obj_set_flex_grow(suggest_qfe, 1);
        lv_obj_set_flex_flow(suggest_qfe, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_clickable(suggest_qfe, true);
        lv_obj_set_scrollable(suggest_qfe, false);
        lv_obj_set_style_flex_cross_place(suggest_qfe, LV_FLEX_ALIGN_CENTER, 0);
        lv_obj_set_style_flex_track_place(suggest_qfe, LV_FLEX_ALIGN_CENTER, 0);
        lv_obj_remove_theme(suggest_qfe, LV_PART_MAIN);
        lv_obj_t * lv_obj_1 = lv_obj_create(suggest_qfe);
        lv_obj_set_width(lv_obj_1, LV_SIZE_CONTENT);
        lv_obj_set_height(lv_obj_1, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(lv_obj_1, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_clickable(lv_obj_1, false);
        lv_obj_set_scrollable(lv_obj_1, false);
        lv_obj_set_style_flex_cross_place(lv_obj_1, LV_FLEX_ALIGN_END, 0);
        lv_obj_set_style_translate_y(lv_obj_1, SUGGESTION_Y, 0);
        lv_obj_remove_theme(lv_obj_1, LV_PART_MAIN);
        lv_obj_t * reading_1 = lv_label_create(lv_obj_1);
        lv_obj_set_name(reading_1, "reading");

        lv_obj_t * setting_1 = lv_label_create(lv_obj_1);
        lv_obj_set_name(setting_1, "setting");

        lv_obj_t * suggest_std = lv_obj_create(suggestions);
        lv_obj_set_name(suggest_std, "suggest_std");
        lv_obj_set_height(suggest_std, lv_pct(100));
        lv_obj_set_flex_grow(suggest_std, 1);
        lv_obj_set_flex_flow(suggest_std, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_clickable(suggest_std, true);
        lv_obj_set_scrollable(suggest_std, false);
        lv_obj_set_style_flex_cross_place(suggest_std, LV_FLEX_ALIGN_CENTER, 0);
        lv_obj_set_style_flex_track_place(suggest_std, LV_FLEX_ALIGN_CENTER, 0);
        lv_obj_remove_theme(suggest_std, LV_PART_MAIN);
        lv_obj_t * lv_obj_2 = lv_obj_create(suggest_std);
        lv_obj_set_width(lv_obj_2, LV_SIZE_CONTENT);
        lv_obj_set_height(lv_obj_2, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(lv_obj_2, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_clickable(lv_obj_2, false);
        lv_obj_set_scrollable(lv_obj_2, false);
        lv_obj_set_style_flex_cross_place(lv_obj_2, LV_FLEX_ALIGN_END, 0);
        lv_obj_set_style_translate_y(lv_obj_2, SUGGESTION_Y, 0);
        lv_obj_remove_theme(lv_obj_2, LV_PART_MAIN);
        lv_obj_t * reading_2 = lv_label_create(lv_obj_2);
        lv_obj_set_name(reading_2, "reading");

        lv_obj_t * setting_2 = lv_label_create(lv_obj_2);
        lv_obj_set_name(setting_2, "setting");

        the_root = page_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

static void page_altimeter_lv_label_0_text_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_label_set_text(obj, lv_subject_get_string(subject_pressure_unit));
}

static void page_altimeter_lv_label_0_style_text_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_text_color(obj, lv_subject_get_color(color_tint), 0);
}

static void page_altimeter_modes_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_bg_color(obj, lv_subject_get_color(color_control), 0);
}

static void page_altimeter_qnh_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_bg_color(obj, lv_subject_get_color(color_surface), 0);
}

static void page_altimeter_qnh_style_bg_opa_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_bg_opa(obj, lv_subject_get_int(subject_altimeter_mode) == 0 ? 255 : 0, 0);
}

static void page_altimeter_set_subject_cb(lv_event_t * e)
{
    LV_UNUSED(e);
    lv_subject_set_int(subject_altimeter_mode, 0);
}

static void page_altimeter_qfe_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_bg_color(obj, lv_subject_get_color(color_surface), 0);
}

static void page_altimeter_qfe_style_bg_opa_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_bg_opa(obj, lv_subject_get_int(subject_altimeter_mode) == 1 ? 255 : 0, 0);
}

static void page_altimeter_set_subject_cb_2(lv_event_t * e)
{
    LV_UNUSED(e);
    lv_subject_set_int(subject_altimeter_mode, 1);
}

static void page_altimeter_std_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_bg_color(obj, lv_subject_get_color(color_surface), 0);
}

static void page_altimeter_std_style_bg_opa_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_bg_opa(obj, lv_subject_get_int(subject_altimeter_mode) == 2 ? 255 : 0, 0);
}

static void page_altimeter_set_subject_cb_3(lv_event_t * e)
{
    LV_UNUSED(e);
    lv_subject_set_int(subject_altimeter_mode, 2);
}

static void page_altimeter_suggestions_style_text_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_text_color(obj, lv_subject_get_color(color_label_2), 0);
}

