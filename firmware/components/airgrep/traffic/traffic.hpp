#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

#include "adsbee/adsbee_protocol.hpp"
#include "esp_err.h"
#include "traffic_protocol.hpp"
#include "traffic_table.hpp"

// The traffic picture: every target the ADSBee reports, kept
// kMaxAgeMs past its last line, and where each was in its last
// kHistorySeconds seconds. Both live in PSRAM behind one mutex. CRC-checked
// lines enter through ingest(), decoded batches through update().
// traffic_changed is published after a report, after an eviction and after a
// sample of the past of a Target. Call on the event loop what changes Traffic.
namespace traffic {
inline constexpr int kMaxAgeMs = 60000;
inline constexpr int kEvictPeriodMs = 1150;
inline constexpr int kSamplePeriodMs = 1000;

struct Counters {
	uint32_t lines = 0, aircraft = 0, flarm = 0, rejected = 0, evicted = 0;
	int64_t last_stats_report_us = 0;
	Stats stats;
};

// Starts the table, eviction and sampling together. A failed start can be
// retried.
esp_err_t start();
// One CSBEE line without the line end. Lines other than #A:, #F: and #S: are
// ignored.
void ingest(const char* text, size_t length, int64_t received_us);
// Applies the reports together, stamping local receipt time.
bool update(std::span<const Target> targets, int64_t received_us);
// Table::set_muted. False before the table has started.
bool set_muted(uint32_t address, Source source, bool muted);
bool read_slots(std::span<uint8_t> out);
bool write_slots(size_t offset, std::span<const uint8_t> bytes);
// Visits every target under the lock. Keep the visitor short.
void each(void (*visit)(const Target&, void*), void* context);
// Table::nearest from the own ship, in no order without its fix, with the
// total present in the same snapshot, or nullopt before the table has started.
std::optional<size_t> nearest(const adsbee::Gnss& own, Tracked* out,
							  size_t limit, uint16_t& present);
// Targets with this address, any source. Returns how many were written, at
// most count.
size_t find(uint32_t address, Target* out, size_t n);
size_t size();
Counters counters();
}
