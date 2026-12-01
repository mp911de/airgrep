#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

#include "adsbee/adsbee_protocol.hpp"
#include "esp_err.h"
#include "traffic_protocol.hpp"
#include "traffic_table.hpp"

namespace traffic {
inline constexpr int kMaxAgeMs = 60000;
inline constexpr int kEvictPeriodMs = 1150;
inline constexpr int kSamplePeriodMs = 1000;

struct Counters {
	uint32_t lines = 0, aircraft = 0, flarm = 0, rejected = 0, evicted = 0;
	int64_t last_stats_report_us = 0;
	Stats stats;
};

esp_err_t start();
void ingest(const char* text, size_t length, int64_t received_us);
bool update(std::span<const Target> targets, int64_t received_us);
bool set_muted(uint32_t address, Source source, bool muted);
bool read_slots(std::span<uint8_t> out);
bool write_slots(size_t offset, std::span<const uint8_t> bytes);
void each(void (*visit)(const Target&, void*), void* context);
std::optional<size_t> nearest(const adsbee::Gnss& own, Tracked* out,
							  size_t limit, uint16_t& present);
size_t find(uint32_t address, Target* out, size_t n);
size_t size();
Counters counters();
}
