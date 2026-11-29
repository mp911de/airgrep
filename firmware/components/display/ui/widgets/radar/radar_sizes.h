#ifndef AIRGREP_RADAR_SIZES_H
#define AIRGREP_RADAR_SIZES_H

/* Every size of the radar in the pixels of the display it is compiled for, from the point constants and the tokens
 * of that display in ui/globals.xml. The design gives the sizes in points. */
#include "airgrep_ui_gen.h"

/* An odd number of points is a token: each display names its pixels. */
#define RADAR_STROKE_WIDTH_PX RADAR_STROKE
/* What a label keeps off is 3 points from it, and a dot reaches 3 points: 4.5 pixels each on a display of 1.5. Between
 * whole pixels the label's 4.5 are 4, and with the dot's they are 9, so the dot takes the half. */
#define RADAR_DOT_RADIUS_PX P3
#define RADAR_DASH_LABEL_GAP_PX P5
#define RADAR_SECTION_LABEL_GAP_PX P1
#define RADAR_TREND_OPTICAL_Y_PX (-P1)
#define RADAR_LABEL_CLEARANCE_PX RADAR_LABEL_CLEARANCE

#define RADAR_RING_WIDTH_PX P2
/* Above and below the outer ring: the track tick and the sections reach into it. The radar grows in width only. */
#define RADAR_OUTER_RING_MARGIN_PX P32
#define RADAR_TICK_LENGTH_PX P12
#define RADAR_INNER_DASH_PX P8
#define RADAR_SECTION_WIDTH_PX P6
#define RADAR_SECTION_TICK_LENGTH_PX P14
#define RADAR_SECTION_TICK_WIDTH_PX P2

#define RADAR_OUTLINE_WIDTH_PX P2
#define RADAR_SYMBOL_RADIUS_PX P16
#define RADAR_LABEL_GAP_PX P20
#define RADAR_DIAGONAL_LABEL_GAP_PX P14
#define RADAR_RING_CLEARANCE_PX P6
/* From the middle of a symbol down to the baseline of the digits beside it. */
#define RADAR_LABEL_BASELINE_PX P6
#define RADAR_LABEL_FLIP_X_PX P100
#define RADAR_TREND_SLOT_WIDTH_PX P18
#define RADAR_TREND_GAP_PX P6

#define RADAR_MAX_TAIL_LENGTH_PX P72
#define RADAR_DOT_SIZE_PX P6
/* The dots begin at the nose of the symbol, this far from its middle: from the nose to the first dot is as far as
 * from dot to dot. */
#define RADAR_TRACK_NOSE P16
#define RADAR_TRACK_CLEAR P20

#define RADAR_WEDGE_INNER_RADIUS_PX P32
#define RADAR_LIMIT_WIDTH_PX P2
#define RADAR_RECOVERY_DASH_PX P8
#define RADAR_RECOVERY_GAP_PX P6
#define RADAR_TAPE_MARK_HEIGHT_PX P4
#define RADAR_TAPE_MARK_MARGIN_PX P2

/* A distance that is compared or travelled, not drawn, keeps its true length: 3 points are half of 6. */
#define RADAR_DOT_STEP_ALL ((float)P12)
#define RADAR_DOT_STEP_SOME ((float)P6)
#define RADAR_DOT_STEP_ENDS ((float)P6 / 2)

#endif
