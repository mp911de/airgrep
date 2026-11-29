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
// The key of the blob in NVS, and what names it to READ_SETTINGS and
// WRITE_SETTINGS over USB.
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
	char own_callsign[traffic::kCallsignSize];  // empty when none is stored
	// IANA name of the chosen zone, as the tz data lists it. Its rule is
	// looked up there, so new tz data applies to it. Empty is UTC.
	char zone[kZoneSize];
};

static_assert(std::has_unique_object_representations_v<Settings>,
			  "a pad byte is a named member");

Settings defaults();

bool valid(const Settings& settings);

// Takes a stored blob. False when its size or a value in it is not valid, out
// is then untouched.
bool decode(const void* blob, size_t size, Settings& out);

// Switching the detection off keeps the zone in use as the chosen zone, so
// the time does not jump.
void set_tz_detect(Settings& settings, bool on, const char* zone_in_use);
// Choosing a zone ends the detection. An empty name is UTC. False for a name
// that does not fit, the settings are then untouched.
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

// Assigns console text to a field: trims surrounding whitespace, rejects
// values that do not fit. Booleans take on, off, true, false, 1, 0. Numbers
// take what their field holds. False on unknown field or bad value.
// An address is hexadecimal within 24 bits, or NONE.
bool assign(Settings& settings, const char* name, const char* value);
size_t format(const Settings& settings, const Field& field, char* out,
			  size_t capacity);
}
