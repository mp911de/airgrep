#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

#include "traffic/traffic_protocol.hpp"

// The settings struct. It is stored as one blob, version first.
//
// A layout that was rolled out and flashed is kept readable. To change the
// position, type, unit or meaning of a field, to remove one, or to append
// one, which changes the size of the blob: ask Mark whether the version goes
// up, and add the migration step that converts the layout before it.
namespace settings {
inline constexpr int kVersion = 1;
inline constexpr char kNvsKey[] = "settings";
inline constexpr int kZoneSize = 64;
inline constexpr int kDefaultTzDetect = 1;
inline constexpr int kDefaultBatteryMah = 5000;
inline constexpr int kDefaultAltitudeFilterFt = 3000;
inline constexpr int kMaxAltitudeFilterFt = 9999;
inline constexpr uint32_t kNoAddress = 0xFFFFFFFFu;

struct Settings {
	uint16_t version;
	uint16_t battery_mah;
	uint32_t own_address;  // 24 bit ICAO address, or kNoAddress
	// Traffic further above or below than this is not shown. 0: no filter.
	uint16_t altitude_filter_ft;
	uint8_t tz_detect;
	char own_callsign[traffic::kCallsignSize];
	char zone[kZoneSize];
};

static_assert(std::has_unique_object_representations_v<Settings>,
			  "a pad byte is a named member");

Settings defaults();

bool valid(const Settings& settings);

bool decode(const void* blob, size_t size, Settings& out);

void set_tz_detect(Settings& settings, bool on, const char* zone_in_use);
bool set_zone(Settings& settings, const char* zone);

enum class Type : uint8_t { text, boolean, number, address };

struct Field {
	const char* name{};
	Type type{};
	size_t offset{}, size{};
	uint32_t largest = 0;
};

const Field* fields(size_t& count);
const Field* find(const char* name);

bool assign(Settings& settings, const char* name, const char* value);
size_t format(const Settings& settings, const Field& field, char* out,
			  size_t capacity);
}
