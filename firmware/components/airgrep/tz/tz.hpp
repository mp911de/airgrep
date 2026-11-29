#pragma once

#include <cstdint>

#include "device.h"
#include "esp_err.h"
#include "locked_state.hpp"
#include "tz_lookup.h"

// Time zone from the GNSS position, looked up in the TZL table in the tzdata
// partition. Policy, in one place: tz_detect on -> detected zone's rule, or
// UTC0 while nothing is detected. tz_detect off -> the rule the table holds
// for the zone setting, UTC0 for a zone it does not know.
// Applied with setenv and tzset.
namespace tz {
inline constexpr char kPartitionLabel[] = "tzdata";
inline constexpr int kPartitionSubtype = 0x40;
inline constexpr int kZoneNameSize = 40;
inline constexpr int kRuleSize = 64;
inline constexpr int kSourceSize = 64;
// GNSS frames arrive at 1 Hz, a zone border crossing may take a minute to
// show.
inline constexpr int kLookupPeriodMs = 60000;

enum class TableStatus : uint8_t { unknown, available, unavailable };

struct State : LockedState<State> {
	TableStatus table_status = TableStatus::unknown;
	uint32_t table_bytes = 0;
	uint16_t zones = 0;
	uint16_t rule_year = 0;  // the year the POSIX rules in the table describe
	char source[kSourceSize]{};  // <tzdb release>/<dataset> the table was
								 // built from
	bool has_detected_zone = false;
	char detected_iana_zone[kZoneNameSize]{};
	char applied_posix_rule[kRuleSize]{};
	int64_t last_zone_match_us = 0;
	esp_err_t last_error = ESP_OK;
};

esp_err_t init();
void apply();
// The table in the partition, null while none is mounted.
const tz_table* mounted_table();
}
