#include "log_session.h"

#include <string.h>

#include "esp_log.h"

static const char* session_tags;
static size_t session_tag_count;
static esp_log_level_t levels_before[LOG_SESSION_MAX_TAGS], default_before;

void log_session_begin(esp_log_level_t level, const char* tags,
					   size_t tag_count) {
	session_tags = tags;
	session_tag_count = tag_count;
	if (!tag_count) {
		default_before = esp_log_get_default_level();
		if (level > default_before) {
			esp_log_level_set("*", level);
		}
	}
	for (size_t i = 0; i < tag_count; i++, tags += strlen(tags) + 1) {
		levels_before[i] = esp_log_level_get(tags);
		if (level > levels_before[i]) {
			esp_log_level_set(tags, level);
		}
	}
}

void log_session_end(void) {
	if (!session_tag_count) {
		esp_log_level_set("*", default_before);
	}
	const char* tag = session_tags;
	for (size_t i = 0; i < session_tag_count; i++, tag += strlen(tag) + 1) {
		esp_log_level_set(tag, levels_before[i]);
	}
}
