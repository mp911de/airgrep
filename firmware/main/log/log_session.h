#pragma once

#include <stddef.h>

#include "esp_log_level.h"

#define LOG_SESSION_MAX_TAGS 16

// Raises the level of tag_count tags, which stand one after the other in
// tags, or the default level without tags, until the end of the session.
void log_session_begin(esp_log_level_t level, const char* tags,
					   size_t tag_count);
void log_session_end(void);
