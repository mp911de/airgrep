#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "airgrep.h"

#ifdef __cplusplus
extern "C" {
#endif

#define AIRGREP_DISPLAY_ABI 2u

typedef struct {
	int32_t width, height;
	void (*follow)(airgrep_connection* connection, const char* serial);
	bool (*step)(uint32_t elapsed_ms);
	const uint8_t* (*pixels)(void);
	void (*touch)(int32_t panel_x, int32_t panel_y, bool down);
	bool (*muted)(void);
	bool (*clicked)(void);
	const char* (*explained)(void);
	void (*load_zones)(const char* path);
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
