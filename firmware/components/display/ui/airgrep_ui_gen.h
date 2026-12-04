#ifndef LVGL_PRO_AIRGREP_UI_GEN_H
#define LVGL_PRO_AIRGREP_UI_GEN_H

#ifndef UI_SUBJECT_STRING_LENGTH
#define UI_SUBJECT_STRING_LENGTH 256
#endif

#ifdef __cplusplus
extern "C" {
#endif

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
    #include "lvgl.h"
#else
    #include "lvgl/lvgl.h"
#endif

#if defined(LV_USE_XML) && LV_USE_XML
    #include "lv_xml/lv_xml.h"
#endif



/* Prototypes for target functions, needed by responsive const definitions */

void airgrep_ui_set_target(uint32_t target);
uint32_t airgrep_ui_get_target(void);
bool airgrep_ui_check_target(uint32_t target);

#define AIRGREP_UI_TARGET_UNDEFINED      (0 << 1)
#define AIRGREP_UI_TARGET_TOUCH_800X480  (1 << 1)
#define AIRGREP_UI_TARGET_RPI_1280X720   (1 << 2)
#define AIRGREP_UI_TARGET_ALL            0x0FFFFFFF

/* By default compile for all targets, allowing to switch to any targets at runtime */
#ifndef AIRGREP_UI_COMPILE_TARGET
#define AIRGREP_UI_COMPILE_TARGET AIRGREP_UI_TARGET_ALL
#endif

#define AIRGREP_UI_CHECK_COMPILE_TARGET(target) (AIRGREP_UI_COMPILE_TARGET & (target) ? 1 : 0)

#define HAIRLINE (1)
/**
 * Of the uppercase headers, one pixel on every display
 */
#define HEADER_LETTER_SPACE (1)
#define FL_PILL_NUDGE (1)
#define PRESSED (lv_color_hex(0x808080))
#define PRESSED_OPACITY_U8 (64)
#define LIGHT_BG (lv_color_hex(0xffffff))
#define DARK_BG (lv_color_hex(0x000000))
#define LIGHT_BG_GROUPED (lv_color_hex(0xefeff4))
#define DARK_BG_GROUPED (lv_color_hex(0x000000))
#define LIGHT_SURFACE (lv_color_hex(0xffffff))
#define DARK_SURFACE (lv_color_hex(0x1c1c1e))
#define LIGHT_SEPARATOR (lv_color_hex(0xc8c7cc))
#define DARK_SEPARATOR (lv_color_hex(0x38383a))
#define LIGHT_LABEL (lv_color_hex(0x000000))
#define DARK_LABEL (lv_color_hex(0xffffff))
#define LIGHT_LABEL_2 (lv_color_hex(0x6d6d72))
#define DARK_LABEL_2 (lv_color_hex(0x98989f))
#define LIGHT_TINT (lv_color_hex(0x007aff))
#define DARK_TINT (lv_color_hex(0x0a84ff))
#define LIGHT_GREEN (lv_color_hex(0x34c759))
#define DARK_GREEN (lv_color_hex(0x30d158))
#define LIGHT_RED (lv_color_hex(0xff3b30))
#define DARK_RED (lv_color_hex(0xff453a))
#define LIGHT_RED_DIM (lv_color_hex(0xf6b1ac))
#define DARK_RED_DIM (lv_color_hex(0x5a1410))
#define LIGHT_YELLOW (lv_color_hex(0xffcc00))
#define DARK_YELLOW (lv_color_hex(0xffd60a))
#define LIGHT_GRID (lv_color_hex(0xaeaeb2))
#define DARK_GRID (lv_color_hex(0x48484a))
#define LIGHT_CONTROL (lv_color_hex(0xe5e5ea))
#define DARK_CONTROL (lv_color_hex(0x2c2c2e))
#define LIGHT_LOGO_DOT (lv_color_hex(0xaeaeb2))
#define DARK_LOGO_DOT (lv_color_hex(0x636366))
#define LIGHT_ON_GREEN (lv_color_hex(0xffffff))
#define DARK_ON_GREEN (lv_color_hex(0x000000))
#define LIGHT_PILL (lv_color_hex(0xe5e5ea))
#define DARK_PILL (lv_color_hex(0x2c2c2e))
#define LIGHT_PILL_LABEL (lv_color_hex(0x3a3a3c))
#define DARK_PILL_LABEL (lv_color_hex(0xd1d1d6))
#define LIGHT_PILL_FLARM (lv_color_hex(0xd6eaff))
#define DARK_PILL_FLARM (lv_color_hex(0x0f2e4d))
#define LIGHT_PILL_FLARM_LABEL (lv_color_hex(0x0a4a8a))
#define DARK_PILL_FLARM_LABEL (lv_color_hex(0x8cc8ff))

/* The pixels of a point constant on the display this image is compiled for. A target chosen at run time would
 * keep the sizes of every display in the image, and a size would be no constant. */
#if AIRGREP_UI_COMPILE_TARGET == AIRGREP_UI_TARGET_TOUCH_800X480
#define P1 (1)
#define P2 (2)
#define P3 (3)
#define P4 (4)
#define P5 (5)
#define P6 (6)
#define P8 (8)
#define P9 (9)
#define P10 (10)
#define P12 (12)
#define P14 (14)
#define P16 (16)
#define P18 (18)
#define P20 (20)
#define P22 (22)
#define P24 (24)
#define P26 (26)
#define P30 (30)
#define P32 (32)
#define P36 (36)
#define P40 (40)
#define P44 (44)
#define P48 (48)
#define P56 (56)
#define P64 (64)
#define P72 (72)
#define P76 (76)
#define P100 (100)
#define P104 (104)
#define P112 (112)
#define P126 (126)
#define P148 (148)
#define P210 (210)
#define P216 (216)
#define P232 (232)
#define P240 (240)
#define P248 (248)
#define P264 (264)
#define P368 (368)
#define P480 (480)
#define STAGE_WIDTH (800)
#define STAGE_HEIGHT (480)
/**
 * Smallest touch target, row and header height
 */
#define TOUCH (64)
#define RADIUS (12)
/**
 * The tail and the way out, 3 points in whole pixels
 */
#define RADAR_STROKE (3)
/**
 * What a radar label keeps off, 3 points cut to whole pixels
 */
#define RADAR_LABEL_CLEARANCE (3)
#define ALERT_STRIP_WIDTH (16)
#define TRAFFIC_WIDTH (400)
#define TRAFFIC_PADDING (12)
#define TRAFFIC_COLUMN_GAP (4)
#define TRAFFIC_TITLE_WIDTH (154)
#define TRAFFIC_ALT_WIDTH (80)
#define TRAFFIC_TREND_WIDTH (18)
#define TRAFFIC_BEARING_WIDTH (36)
#define TRAFFIC_DISTANCE_WIDTH (72)
#define SWIPE_ACTION_WIDTH (144)
/**
 * 33 modules of p5 each
 */
#define QR_SIZE (165)
#define BATTERY_NUB (6)
#define BATTERY_TERMINAL_RADIUS (1)
#define BOLT_CUT_INSET (8)
#define BOLT_INSET (10)
#define BATTERY_SLASH_INSET (3)
#define SPEAKER_SLASH_GROWN (2)
#define WIFI_SLASH_GROWN (1)
#define BELL_SLASH_GROWN (1)
/**
 * 1 where a header symbol of 26 points is odd in pixels: flex centres it on the upper pixel, the design on the lower one
 */
#define HEADER_SYMBOL_HALF_PIXEL (0)
#define STARTUP_UNIT_Y (263)
#define STARTUP_GREETING_Y (346)
#define CHARGE_Y (0)
#define NO_FIX_PAD_TOP (7)
#define NO_FIX_PAD_BOTTOM (7)
#define TRAFFIC_TITLE_Y (4)
#define TRAFFIC_PILL_Y (35)
#define TRAFFIC_PILL_PAD_VER (1)
#define READOUT_PILL_PAD_VER (1)
#define SUGGESTION_Y (-2)
/**
 * From the top of a line of font_text 1.4 times its size down to its label
 */
#define TEXT_LINE_TOP (1)
/**
 * Between two labels of font_text, so that a line is 1.4 times its size
 */
#define TEXT_LINE_SPACE (3)
#elif AIRGREP_UI_COMPILE_TARGET == AIRGREP_UI_TARGET_RPI_1280X720
#define P1 (2)
#define P2 (3)
#define P3 (5)
#define P4 (6)
#define P5 (8)
#define P6 (9)
#define P8 (12)
#define P9 (14)
#define P10 (15)
#define P12 (18)
#define P14 (21)
#define P16 (24)
#define P18 (27)
#define P20 (30)
#define P22 (33)
#define P24 (36)
#define P26 (39)
#define P30 (45)
#define P32 (48)
#define P36 (54)
#define P40 (60)
#define P44 (66)
#define P48 (72)
#define P56 (84)
#define P64 (96)
#define P72 (108)
#define P76 (114)
#define P100 (150)
#define P104 (156)
#define P112 (168)
#define P126 (189)
#define P148 (222)
#define P210 (315)
#define P216 (324)
#define P232 (348)
#define P240 (360)
#define P248 (372)
#define P264 (396)
#define P368 (552)
#define P480 (720)
#define STAGE_WIDTH (1280)
#define STAGE_HEIGHT (720)
/**
 * Smallest touch target, row and header height
 */
#define TOUCH (96)
#define RADIUS (18)
/**
 * The tail and the way out, 3 points in whole pixels
 */
#define RADAR_STROKE (4)
/**
 * What a radar label keeps off, 3 points cut to whole pixels
 */
#define RADAR_LABEL_CLEARANCE (4)
#define ALERT_STRIP_WIDTH (24)
#define TRAFFIC_WIDTH (600)
#define TRAFFIC_PADDING (18)
#define TRAFFIC_COLUMN_GAP (6)
#define TRAFFIC_TITLE_WIDTH (231)
#define TRAFFIC_ALT_WIDTH (120)
#define TRAFFIC_TREND_WIDTH (27)
#define TRAFFIC_BEARING_WIDTH (54)
#define TRAFFIC_DISTANCE_WIDTH (108)
#define SWIPE_ACTION_WIDTH (216)
/**
 * 33 modules of p5 each
 */
#define QR_SIZE (264)
#define BATTERY_NUB (10)
#define BATTERY_TERMINAL_RADIUS (2)
#define BOLT_CUT_INSET (12)
#define BOLT_INSET (15)
#define BATTERY_SLASH_INSET (4)
#define SPEAKER_SLASH_GROWN (2)
#define WIFI_SLASH_GROWN (1)
#define BELL_SLASH_GROWN (0)
/**
 * 1 where a header symbol of 26 points is odd in pixels: flex centres it on the upper pixel, the design on the lower one
 */
#define HEADER_SYMBOL_HALF_PIXEL (1)
#define STARTUP_UNIT_Y (395)
#define STARTUP_GREETING_Y (519)
#define CHARGE_Y (-1)
#define NO_FIX_PAD_TOP (10)
#define NO_FIX_PAD_BOTTOM (11)
#define TRAFFIC_TITLE_Y (5)
#define TRAFFIC_PILL_Y (52)
#define TRAFFIC_PILL_PAD_VER (2)
#define READOUT_PILL_PAD_VER (1)
#define SUGGESTION_Y (-3)
/**
 * From the top of a line of font_text 1.4 times its size down to its label
 */
#define TEXT_LINE_TOP (2)
/**
 * Between two labels of font_text, so that a line is 1.4 times its size
 */
#define TEXT_LINE_SPACE (4)
#else
#error "AIRGREP_UI_COMPILE_TARGET has to name the one target of the display this image is for"
#endif


#ifndef LV_XML_EVAL_STRING_BUF_SIZE
    #define LV_XML_EVAL_STRING_BUF_SIZE 256
#endif

/**
 * Animation path of a style transition with a `bezier(…)` easing. The control
 * points come from the transition descriptor's `user_data`, as a transition
 * descriptor cannot store animation parameters itself.
 */
static inline int32_t airgrep_ui_style_transition_bezier_path_helper(const lv_anim_t * a)
{
    const lv_anim_bezier3_para_t * para = (const lv_anim_bezier3_para_t *)lv_anim_get_user_data(a);
    if(para == NULL) return lv_anim_path_linear(a);

    lv_anim_t a_tmp = *a;
    lv_anim_set_bezier3_param(&a_tmp, para->x1, para->y1, para->x2, para->y2);
    return lv_anim_path_custom_bezier3(&a_tmp);
}

extern lv_obj_t * home;

extern lv_style_t style_pressed;
extern lv_style_t style_pressed_clear;

extern lv_font_t * font_label;
extern lv_font_t * font_small;
extern lv_font_t * font_text;
extern lv_font_t * font_title;
extern lv_font_t * font_data;
extern lv_font_t * font_display;
extern lv_font_t * font_stored;


extern const void * symbol_light;
extern const void * symbol_airliner;
extern const void * symbol_glider;
extern const void * symbol_helicopter;
extern const void * symbol_balloon;
extern const void * symbol_unknown;
extern const void * symbol_simple;
extern const void * symbol_paper_plane;
extern const void * icon_gps_3d;
extern const void * icon_gps_2d;
extern const void * icon_gps_search;
extern const void * icon_gps_antenna;
extern const void * icon_gps_fault;
extern const void * icon_wifi;
extern const void * icon_wifi_off;
extern const void * icon_speaker;
extern const void * icon_speaker_off;
extern const void * icon_zoomin;
extern const void * icon_zoomout;
extern const void * icon_stepper_plus;
extern const void * icon_stepper_minus;
extern const void * icon_track;
extern const void * icon_track_on;
extern const void * icon_bell_slash;
extern const void * icon_bell;
extern const void * icon_qrcode;
extern const void * icon_chevron_left;
extern const void * icon_chevron_right;
extern const void * icon_delete;
extern const void * icon_check;
extern const void * icon_chosen;
extern const void * icon_bolt;
extern const void * icon_bolt_cut;
extern const void * icon_bolt_line;
extern const void * icon_battery_slash;
extern const void * icon_battery_slash_cut;
extern const void * logo_air;
extern const void * logo_grep;
extern const void * logo_plane;
extern const void * icon_signal_0;
extern const void * icon_signal_1;
extern const void * icon_signal_2;
extern const void * icon_signal_3;
extern const void * icon_barometer;

extern lv_subject_t * color_bg;
extern lv_subject_t * color_bg_grouped;
extern lv_subject_t * color_surface;
extern lv_subject_t * color_separator;
extern lv_subject_t * color_label;
extern lv_subject_t * color_label_2;
extern lv_subject_t * color_tint;
extern lv_subject_t * color_green;
extern lv_subject_t * color_red;
extern lv_subject_t * color_red_dim;
extern lv_subject_t * color_yellow;
extern lv_subject_t * color_grid;
extern lv_subject_t * color_control;
extern lv_subject_t * color_on_green;
extern lv_subject_t * color_logo_dot;
extern lv_subject_t * color_pill;
extern lv_subject_t * color_pill_label;
extern lv_subject_t * color_pill_flarm;
extern lv_subject_t * color_pill_flarm_label;
extern lv_subject_t * subject_time;
extern lv_subject_t * subject_health;
extern lv_subject_t * subject_battery;
extern lv_subject_t * subject_battery_fill;
extern lv_subject_t * subject_battery_state;
extern lv_subject_t * subject_antenna;
extern lv_subject_t * subject_gps;
extern lv_subject_t * subject_gps_symbol;
extern lv_subject_t * subject_wifi;
extern lv_subject_t * subject_muted;
extern lv_subject_t * subject_page;
extern lv_subject_t * subject_page_opening;
extern lv_subject_t * subject_page_closing;
extern lv_subject_t * subject_time_zone;
extern lv_subject_t * subject_wifi_network;
extern lv_subject_t * subject_wifi_password;
extern lv_subject_t * subject_wifi_join;
extern lv_subject_t * subject_battery_remaining;
extern lv_subject_t * subject_satellites;
extern lv_subject_t * subject_signal;
extern lv_subject_t * subject_theme_dark;
extern lv_subject_t * subject_brightness_rows;
extern lv_subject_t * subject_brightness_automatic;
extern lv_subject_t * subject_brightness_step;
extern lv_subject_t * subject_track_history;
extern lv_subject_t * subject_symbol_style;
extern lv_subject_t * subject_conflict_indicator;
extern lv_subject_t * subject_time_zone_automatic;
extern lv_subject_t * subject_zone;
extern lv_subject_t * subject_radar_range;
extern lv_subject_t * subject_icao;
extern lv_subject_t * subject_callsign;
extern lv_subject_t * subject_altitude_filter;
extern lv_subject_t * subject_device_id;
extern lv_subject_t * subject_version;
extern lv_subject_t * subject_alert_phase;
extern lv_subject_t * subject_alert;
extern lv_subject_t * subject_altitude_readout;
extern lv_subject_t * subject_altitude_readout_value;
extern lv_subject_t * subject_altitude_readout_setting;
extern lv_subject_t * subject_altimeter_mode;
extern lv_subject_t * subject_pressure_unit;

void header_left_clicked(lv_event_t * e);
void header_middle_clicked(lv_event_t * e);
void header_right_clicked(lv_event_t * e);
void zoom_out_clicked(lv_event_t * e);
void zoom_in_clicked(lv_event_t * e);

void airgrep_ui_init_gen(const char * asset_path);

#include "components/cause_row_gen.h"
#include "components/chevron_gen.h"
#include "components/choice_row_gen.h"
#include "components/license_row_gen.h"
#include "components/list_group_gen.h"
#include "components/list_row_gen.h"
#include "components/nav_bar_gen.h"
#include "components/page_altimeter_gen.h"
#include "components/page_altitude_gen.h"
#include "components/page_callsign_gen.h"
#include "components/page_gen.h"
#include "components/page_icao_gen.h"
#include "components/page_license_gen.h"
#include "components/page_licenses_gen.h"
#include "components/page_system_gen.h"
#include "components/page_time_zone_gen.h"
#include "components/page_wifi_gen.h"
#include "components/page_zones_gen.h"
#include "components/section_header_gen.h"
#include "components/segmented_symbols_gen.h"
#include "components/segmented_theme_gen.h"
#include "components/status_header_gen.h"
#include "components/stepper_brightness_gen.h"
#include "components/traffic_header_gen.h"
#include "screens/charger_gen.h"
#include "screens/home_gen.h"
#include "screens/startup_gen.h"
#include "widgets/entry_field/entry_field_gen.h"
#include "widgets/keyboard/keyboard_gen.h"
#include "widgets/logo/logo_gen.h"
#include "widgets/radar/radar_gen.h"
#include "widgets/traffic_table/traffic_table_gen.h"

#ifdef __cplusplus
}
#endif

#endif
