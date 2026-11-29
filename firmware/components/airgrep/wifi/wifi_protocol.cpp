#include "wifi_protocol.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace wifi {
bool decode_config(const char* text, size_t length, Config& out) {
	constexpr size_t prefix = sizeof kApReply - 1;
	if (length < prefix || std::memcmp(text, kApReply, prefix) != 0) {
		return false;
	}
	char buffer[8 + kApSsidSize + kApPasswordSize];
	const size_t n = length - prefix < sizeof buffer - 1 ? length - prefix
														 : sizeof buffer - 1;
	std::memcpy(buffer, text + prefix, n);
	buffer[n] = 0;
	char* fields[4] = {buffer};
	for (int i = 1; i < 4; i++) {
		char* comma = std::strchr(fields[i - 1], ',');
		if (!comma) {
			return false;
		}
		*comma = 0;
		fields[i] = comma + 1;
	}
	if (!*fields[0] || !*fields[3]) {
		return false;
	}
	out = Config{};
	out.enabled = std::strtol(fields[0], nullptr, 10) != 0;
	std::strncpy(out.ssid, fields[1], sizeof out.ssid - 1);
	std::strncpy(out.password, fields[2], sizeof out.password - 1);
	out.channel = uint8_t(std::strtoul(fields[3], nullptr, 10));
	return true;
}

bool format_set(const Config& config, char* out, size_t capacity) {
	const int n = std::snprintf(out, capacity, "%s%d,%s,%s,%u", kApSetCommand,
								config.enabled ? 1 : 0, config.ssid,
								config.password, unsigned(config.channel));
	return n > 0 && std::cmp_less(n, capacity);
}
}
