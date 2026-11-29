#ifndef DISPLAY_OFFSET_H
#define DISPLAY_OFFSET_H

/* A place relative to the own ship as it is now: to the right of its track and
 * ahead of it, in nautical miles. The radar is track up. */
typedef struct {
	float right_nm;
	float ahead_nm;
} display_offset_t;

/* The places of a Target's tail, one per second. */
#define DISPLAY_TAIL_SAMPLES 60

#endif
