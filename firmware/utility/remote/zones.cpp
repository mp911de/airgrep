#include "zones.hpp"

#include <cmath>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "tz/tz_lookup.h"
#include "tz/tz_rule.hpp"

namespace remote::zones {
namespace {
constexpr int32_t kMicrodegrees = 1'000'000;
constexpr int64_t kDayMinutes = 1440;

struct Table {
	std::vector<char> blob;
	tz_table lookup{};
	bool mounted = false;
	std::unordered_map<std::string_view, uint16_t> by_name;
	std::vector<display::Zone> zones;
	std::string abbreviation;
};

Table& table() {
	static Table loaded;
	return loaded;
}

const char* rule_of(const char* zone) {
	if (!zone || !zone[0]) {
		return "";
	}
	const Table& known = table();
	const auto found = known.by_name.find(zone);
	return found == known.by_name.end()
			   ? ""
			   : tz_posix(&known.lookup, found->second);
}
}

void load(const char* path) {
	Table& loaded = table();
	loaded = {};
	std::ifstream file(path, std::ios::binary);
	loaded.blob.assign(std::istreambuf_iterator<char>(file), {});
	loaded.mounted = tz_init(&loaded.lookup, loaded.blob.data(),
							 static_cast<uint32_t>(loaded.blob.size())) != 0;
	const uint16_t count = loaded.mounted ? tz_zone_count(&loaded.lookup) : 0;
	loaded.by_name.reserve(count);
	for (uint16_t zone = 1; zone < count; zone++) {
		loaded.by_name.emplace(tz_name(&loaded.lookup, zone), zone);
	}
}

std::span<const display::Zone> zones(int64_t utc_s) {
	Table& known = table();
	if (known.mounted) {
		display::list_zones(known.lookup, utc_s, known.zones);
	}
	return known.zones;
}

const char* at(double latitude, double longitude) {
	const Table& known = table();
	if (!known.mounted || !std::isfinite(latitude) ||
		!std::isfinite(longitude) || latitude < -90.0 || latitude > 90.0 ||
		longitude < -180.0 || longitude > 180.0) {
		return "";
	}
	const uint16_t zone =
		tz_lookup(&known.lookup,
				  static_cast<int32_t>(std::lround(latitude * kMicrodegrees)),
				  static_cast<int32_t>(std::lround(longitude * kMicrodegrees)));
	return zone == TZ_INVALID || zone == 0 ? "" : tz_name(&known.lookup, zone);
}

display::Clock local(const char* zone, int64_t utc_s) {
	const tz::LocalTime time = tz::local_time(rule_of(zone), utc_s);
	const int64_t minutes =
		((utc_s + time.east_s) / 60 % kDayMinutes + kDayMinutes) % kDayMinutes;
	std::string& abbreviation = table().abbreviation;
	abbreviation = time.abbreviation;
	return {static_cast<uint8_t>(minutes / 60),
			static_cast<uint8_t>(minutes % 60), abbreviation.c_str()};
}
}
