#include "traffic.hpp"

#include <cstring>
#include <mutex>
#include <new>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "events/events.hpp"
#include "loop.hpp"
#include "traffic_table.hpp"

namespace traffic {
namespace {
constexpr const char* tag = "traffic";
Target* slots;
Table* table;
Counters count;
// traffic_changed is published on the loop, without the mutex: the
// subscribers read the table.
std::mutex mutex;

loop::Result evict(loop::Handle handle, loop::Value&) {
	const int64_t now = esp_timer_get_time();
	size_t evicted = 0;
	{
		const std::scoped_lock guard(mutex);
		if (table && loop::pending(handle)) {
			evicted = table->evict(now, kMaxAgeMs);
			count.evicted += evicted;
		}
	}
	if (evicted) {
		events::publish(events::Event::traffic_changed());
	}
	return loop::Result::done;
}

// The past of a Target is the tail a display draws, so a sample changes
// Traffic while the table holds a Target.
loop::Result sample(loop::Handle, loop::Value&) {
	const int64_t now = esp_timer_get_time();
	bool sampled = false;
	{
		const std::scoped_lock guard(mutex);
		table->sample(now);
		sampled = table->size() != 0;
	}
	if (sampled) {
		events::publish(events::Event::traffic_changed());
	}
	return loop::Result::done;
}
}

esp_err_t start() {
	const std::scoped_lock guard(mutex);
	if (table) {
		return ESP_OK;
	}
	auto* targets = static_cast<Target*>(heap_caps_malloc(
		sizeof(Target) * kMaxTargets, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
	if (!targets) {
		return ESP_ERR_NO_MEM;
	}
	const size_t positions = size_t{kMaxTargets} * kHistorySeconds;
	auto* history = static_cast<Position*>(heap_caps_malloc(
		sizeof(Position) * positions, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
	if (!history) {
		heap_caps_free(targets);
		return ESP_ERR_NO_MEM;
	}
	for (size_t i = 0; i < kMaxTargets; i++) {
		new (targets + i) Target{};
	}
	for (size_t i = 0; i < positions; i++) {
		new (history + i) Position{};
	}
	auto eviction =
		loop::schedule_periodic(kEvictPeriodMs, {"traffic evict", evict});
	if (!eviction.valid() ||
		!loop::schedule_periodic(kSamplePeriodMs, {"traffic sample", sample})
			 .valid()) {
		loop::cancel(eviction);
		heap_caps_free(history);
		heap_caps_free(targets);
		return ESP_ERR_NO_MEM;
	}
	static Table storage(targets, kMaxTargets, history);
	slots = targets;
	table = &storage;
	ESP_LOGI(tag, "%u targets, %u KB, %u s of past, %u KB",
			 unsigned(kMaxTargets),
			 unsigned(sizeof(Target) * kMaxTargets / 1024),
			 unsigned(kHistorySeconds),
			 unsigned(sizeof(Position) * positions / 1024));
	return ESP_OK;
}

void ingest(const char* text, size_t length, int64_t received_us) {
	Target target;
	Stats stats;
	const Line line = classify(text, length);
	bool decoded = false;
	switch (line) {
		case Line::aircraft:
			decoded = decode_aircraft(text, length, target);
			break;
		case Line::flarm:
			decoded = decode_flarm(text, length, target);
			break;
		case Line::stats:
			decoded = decode_stats(text, length, stats);
			break;
		default:
			return;
	}
	{
		const std::scoped_lock guard(mutex);
		if (!table) {
			return;
		}
		count.lines++;
		if (!decoded) {
			count.rejected++;
			return;
		}
		if (line == Line::stats) {
			count.stats = stats;
			count.last_stats_report_us = received_us;
			return;
		}
		if (line == Line::aircraft) {
			count.aircraft++;
		} else {
			count.flarm++;
		}
		table->upsert(target, received_us);
	}
	events::publish(events::Event::traffic_changed());
}

void each(void (*visit)(const Target&, void*), void* context) {
	const std::scoped_lock guard(mutex);
	if (!table) {
		return;
	}
	table->each([&](const Target& target) { visit(target, context); });
}

bool update(std::span<const Target> targets, int64_t received_us) {
	{
		const std::scoped_lock guard(mutex);
		if (!table) {
			return false;
		}
		for (const Target& target : targets) {
			table->upsert(target, received_us);
		}
	}
	events::publish(events::Event::traffic_changed());
	return true;
}

bool set_muted(uint32_t address, Source source, bool muted) {
	size_t changed = 0;
	{
		const std::scoped_lock guard(mutex);
		if (!table) {
			return false;
		}
		changed = table->set_muted(address, source, muted);
	}
	if (changed) {
		events::publish(events::Event::traffic_changed());
	}
	return true;
}

bool read_slots(std::span<uint8_t> out) {
	const std::scoped_lock guard(mutex);
	if (!table || out.size() != sizeof(Target) * kMaxTargets) {
		return false;
	}
	std::memcpy(out.data(), slots, out.size());
	return true;
}

bool write_slots(size_t offset, std::span<const uint8_t> bytes) {
	{
		const std::scoped_lock guard(mutex);
		if (!table || !table->write_bytes(offset, bytes)) {
			return false;
		}
	}
	events::publish(events::Event::traffic_changed());
	return true;
}

std::optional<size_t> nearest(const adsbee::Gnss& own, Tracked* out,
							  size_t limit, uint16_t& present) {
	const Reference reference{own.position.latitude, own.position.longitude};
	const std::scoped_lock guard(mutex);
	if (!table) {
		return std::nullopt;
	}
	static_assert(kMaxTargets <= UINT16_MAX);
	present = static_cast<uint16_t>(table->size());
	if (!limit) {
		return 0;
	}
	return table->nearest(
		own.position.fix != adsbee::Fix::none ? &reference : nullptr, out,
		limit);
}

size_t find(uint32_t address, Target* out, size_t n) {
	const std::scoped_lock guard(mutex);
	if (!table) {
		return 0;
	}
	return table->find(address, out, n);
}

size_t size() {
	const std::scoped_lock guard(mutex);
	if (!table) {
		return 0;
	}
	return table->size();
}

Counters counters() {
	if (!table) {
		return Counters{};
	}
	const std::scoped_lock guard(mutex);
	return count;
}
}
