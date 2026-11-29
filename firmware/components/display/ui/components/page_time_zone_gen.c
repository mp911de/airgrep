#include "page_time_zone_gen.h"
#include "../airgrep_ui.h"

static void page_time_zone_sheet_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject);

lv_obj_t * page_time_zone_create(lv_obj_t * parent)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if AIRGREP_UI_CHECK_COMPILE_TARGET(AIRGREP_UI_TARGET_ALL)
    if (airgrep_ui_check_target(AIRGREP_UI_TARGET_ALL)) {
        lv_obj_t * page_0 = page_create(parent, 7);
        lv_obj_set_name_static(page_0, "page_time_zone_#");

        nav_bar_create(page_0, "time_zone", 7, 1);

        lv_obj_t * sheet = lv_obj_create(page_0);
        lv_obj_set_name(sheet, "sheet");
        lv_obj_set_width(sheet, lv_pct(100));
        lv_obj_set_flex_grow(sheet, 1);
        lv_obj_set_flex_flow(sheet, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_scroll_dir(sheet, LV_DIR_VER);
        lv_obj_set_scroll_elastic(sheet, false);
        lv_obj_set_scrollbar_mode(sheet, LV_SCROLLBAR_MODE_ACTIVE);
        lv_obj_set_style_width(sheet, P4, LV_PART_SCROLLBAR);
        lv_obj_set_style_radius(sheet, P2, LV_PART_SCROLLBAR);
        lv_obj_set_style_pad_right(sheet, P2, LV_PART_SCROLLBAR);
        lv_obj_set_style_bg_opa(sheet, (255 * 100 / 100), LV_PART_SCROLLBAR);
        lv_subject_add_observer_obj(color_grid, page_time_zone_sheet_style_bg_color_binding_cb, sheet, NULL);
        lv_obj_remove_theme(sheet, LV_PART_MAIN);
        section_header_create(sheet, "section_quick_access");

        lv_obj_t * quick_list = list_group_create(sheet);
        lv_obj_set_name(quick_list, "quick_list");

        section_header_create(sheet, "section_regions");

        lv_obj_t * region_list = list_group_create(sheet);
        lv_obj_set_name(region_list, "region_list");

        the_root = page_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

static void page_time_zone_sheet_style_bg_color_binding_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    lv_obj_set_style_bg_color(obj, lv_subject_get_color(color_grid), LV_PART_SCROLLBAR);
}
