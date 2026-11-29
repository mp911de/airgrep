#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "airgrep.h"

// Call all display functions on the UI thread.

#ifdef __cplusplus
extern "C" {
#endif

#define AIRGREP_DISPLAY_ABI 2u

typedef struct {
	int32_t width, height;
	// Shows what the connection read, or stops background work when connection
	// is NULL. A different serial starts a new display.
	void (*follow)(airgrep_connection* connection, const char* serial);
	// Lets this much time pass. True when the pixels changed.
	bool (*step)(uint32_t elapsed_ms);
	// Width times height pixels of four bytes, blue, green, red and one unused.
	const uint8_t* (*pixels)(void);
	void (*touch)(int32_t panel_x, int32_t panel_y, bool down);
	bool (*muted)(void);
	// Whether a touch landed on a touch zone since the last call. The touch
	// lands in step.
	bool (*clicked)(void);
	// What the display made of the last picture. Valid until the next call.
	const char* (*explained)(void);
	// Reads the time zone table of the device, tzdata.bin, from this file.
	void (*load_zones)(const char* path);
	// Waits until the conflict engine has answered all the display asked it,
	// at most this long. False when it has not.
	bool (*wait_for_conflicts)(uint32_t timeout_ms);
} airgrep_display_api;

// Returns a table for the lifetime of the loaded library, or NULL for an
// unsupported ABI version or table size.
typedef const airgrep_display_api* airgrep_display_getter(uint32_t version,
														  size_t size);
typedef airgrep_display_getter* airgrep_display_getter_ptr;
airgrep_display_getter airgrep_display_get_api;

#ifdef __cplusplus
}
#endif
