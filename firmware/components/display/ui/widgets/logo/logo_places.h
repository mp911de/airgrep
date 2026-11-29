/* Written by tools/symbols/symbols.py with the bitmaps of the logo. Where its pieces lie on each display, in pixels:
 * the bitmaps as images/manifest.json has them, the pill as its rectangle in assets/logo.svg on whole pixels. The
 * middle of the first dot and the way from dot to dot are tenths of a pixel. */
#ifndef AIRGREP_LOGO_PLACES_H
#define AIRGREP_LOGO_PLACES_H

#if AIRGREP_UI_COMPILE_TARGET == AIRGREP_UI_TARGET_TOUCH_800X480
#define PILL_X 216
#define PILL_Y 3
#define PILL_WIDTH 261
#define PILL_HEIGHT 120
#define AIR_X 90
#define AIR_Y 16
#define GREP_X 247
#define GREP_Y 34
#define PLANE_X 36
#define PLANE_Y 28
#define DOT_SIZE 9
#define DOT_FIRST_X 75
#define DOT_FIRST_Y 205
#define DOT_PITCH 211
#elif AIRGREP_UI_COMPILE_TARGET == AIRGREP_UI_TARGET_RPI_1280X720
#define PILL_X 324
#define PILL_Y 5
#define PILL_WIDTH 391
#define PILL_HEIGHT 179
#define AIR_X 136
#define AIR_Y 24
#define GREP_X 371
#define GREP_Y 51
#define PLANE_X 54
#define PLANE_Y 42
#define DOT_SIZE 13
#define DOT_FIRST_X 113
#define DOT_FIRST_Y 308
#define DOT_PITCH 316
#else
#error "tools/symbols/symbols.py draws no logo for this display"
#endif

#endif
