#pragma once

#include <cmath>
#include <cstddef>
#include <cstdio>

inline int format_hours_minutes(float hours, char* out, size_t size) {
	const long minutes = std::lround(hours * 60);
	return std::snprintf(out, size, "%02ld:%02ld", minutes / 60, minutes % 60);
}
