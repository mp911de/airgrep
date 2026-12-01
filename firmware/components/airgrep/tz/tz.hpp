#pragma once

#include <cstdint>

#include "device.h"
#include "esp_err.h"
#include "locked_state.hpp"
#include "tz_lookup.h"

namespace tz {
inline constexpr char kPartitionLabel[] = "tzdata";
inline constexpr int kPartitionSubtype = 0x40;
inline constexpr int kZoneNameSize = 40;
inline constexpr int kRuleSize = 64;
inline constexpr int kSourceSize = 64;
inline constexpr int kLookupPeriodMs = 60000;

enum class TableStatus : uint8_t { unknown, available, unavailable };

struct State : LockedState<State> {
	TableStatus table_status = TableStatus::unknown;
	uint32_t table_bytes = 0;
	uint16_t zones = 0;
	uint16_t rule_year = 0;
	char source[kSourceSize]{};
	bool has_detected_zone = false;
	char detected_iana_zone[kZoneNameSize]{};
	char applied_posix_rule[kRuleSize]{};
	int64_t last_zone_match_us = 0;
	esp_err_t last_error = ESP_OK;
};

esp_err_t init();
void apply();
const tz_table* mounted_table();
}
