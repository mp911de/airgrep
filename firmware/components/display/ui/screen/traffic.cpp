#include <algorithm>
#include <array>
#include <cstdio>
#include <iterator>
#include <span>

#include "conflicts/conflicts.hpp"
#include "screen.hpp"
#include "widgets/radar/radar.h"
#include "widgets/traffic_table/traffic_table.h"

namespace display::screen {
namespace {
constexpr size_t MAX_BEYOND_ROWS = 10;

lv_obj_t* radar;
lv_obj_t* table;
conflicts::Level table_highest_level = conflicts::Level::other;

void zoom(int steps) {
	const auto range =
		std::ranges::find(RANGES_NM, lv_subject_get_int(subject_radar_range));
	if (range == std::end(RANGES_NM)) {
		return;
	}
	const auto wanted = range - std::begin(RANGES_NM) + steps;
	if (wanted >= 0 && wanted < std::ssize(RANGES_NM)) {
		actions.set_radar_range(RANGES_NM[wanted]);
	}
}

const void* symbol(traffic::TargetKind kind) {
	switch (kind) {
		case traffic::TargetKind::light:
			return symbol_light;
		case traffic::TargetKind::airliner:
			return symbol_airliner;
		case traffic::TargetKind::glider:
			return symbol_glider;
		case traffic::TargetKind::helicopter:
			return symbol_helicopter;
		case traffic::TargetKind::balloon:
			return symbol_balloon;
		case traffic::TargetKind::unknown:
			break;
	}
	return symbol_unknown;
}

traffic_source_t row_source(traffic::Source source) {
	switch (source) {
		case traffic::Source::adsb:
		case traffic::Source::adsb_other:
			return TRAFFIC_ADSB;
		case traffic::Source::adsr:
			return TRAFFIC_ADSR;
		case traffic::Source::tisb:
			return TRAFFIC_TISB;
		case traffic::Source::flarm:
			return TRAFFIC_FLARM;
		case traffic::Source::other:
			break;
	}
	return TRAFFIC_UNKNOWN_SOURCE;
}

constexpr uint32_t encode_row_id(traffic::TargetId target) {
	return static_cast<uint32_t>(target.source) << 24U | target.address;
}

constexpr traffic::TargetId decode_row_id(uint32_t id) {
	return {id & 0xFFFFFFU, static_cast<traffic::Source>(id >> 24U)};
}

void target_action(traffic_action_t action, uint32_t id) {
	const traffic::TargetId target = decode_row_id(id);
	if (action == TRAFFIC_ACTION_OWN_SHIP) {
		actions.set_own_ship(target.address);
	} else {
		actions.set_muted(target, action == TRAFFIC_ACTION_MUTE);
	}
}

conflicts::Level attention(const Target& target) {
	return target.muted ? conflicts::Level::other : target.level;
}

radar_target_t to_radar(const Target& target, bool tracks) {
	radar_target_t out{};
	out.symbol = symbol(target.kind);
	out.level = static_cast<conflict_level_t>(target.level);
	out.muted = target.muted;
	out.track_valid = target.track_valid;
	out.bearing_deg = static_cast<int16_t>(target.bearing_deg);
	out.track_deg = static_cast<int16_t>(target.track_deg);
	out.relative_altitude_hundreds_ft =
		target.relative_altitude_hundreds_ft.value_or(0);
	out.relative_altitude_unknown = !target.relative_altitude_hundreds_ft;
	out.vertical_trend = static_cast<int8_t>(target.vertical_trend);
	out.distance_nm = target.distance_nm;
	const bool show_track = tracks && !target.muted;
	out.predicted = show_track && target.predicted;
	out.speed_kt = out.predicted ? target.speed_kt : 0;
	out.turn_dps = out.predicted ? target.turn_dps : 0;
	out.tail_count =
		show_track ? std::min<size_t>(target.tail_count, kTailSamples) : 0;
	std::copy_n(target.tail, out.tail_count, out.tail);
	return out;
}

void show_radar(std::span<const Target> inside, std::span<const Target> beyond,
				bool tracks) {
	std::array<int16_t, RADAR_MAX_TARGETS> bearings{};
	std::array<conflict_level_t, RADAR_MAX_TARGETS> levels{};
	inside = inside.first(std::min<size_t>(inside.size(), RADAR_MAX_TARGETS));
	for (size_t i = 0; i < inside.size(); i++) {
		const radar_target_t target = to_radar(inside[i], tracks);
		radar_set_target(radar, static_cast<uint32_t>(i), &target);
	}
	radar_set_target_count(radar, static_cast<uint32_t>(inside.size()));
	size_t marked = 0;
	for (const Target& target : beyond) {
		if (target.show_beyond_ring_marker && marked < bearings.size()) {
			levels[marked] = static_cast<conflict_level_t>(attention(target));
			bearings[marked++] = static_cast<int16_t>(target.bearing_deg);
		}
	}
	radar_set_beyond(radar, bearings.data(), levels.data(),
					 static_cast<uint32_t>(marked));
}

radar_band_level_t radar_region(conflicts::BandRegion region) {
	switch (region) {
		case conflicts::BandRegion::preventive:
			return RADAR_BAND_PREVENTIVE;
		case conflicts::BandRegion::corrective:
			return RADAR_BAND_CORRECTIVE;
		case conflicts::BandRegion::warning:
			return RADAR_BAND_WARNING;
		case conflicts::BandRegion::recovery:
			return RADAR_BAND_RECOVERY;
	}
	return RADAR_BAND_NONE;
}

void show_tape(radar_tape_t tape, std::span<const conflicts::Band> source,
			   float units_per_half_tape) {
	std::array<radar_tape_band_t, RADAR_MAX_BANDS> bands{};
	size_t count = 0;
	for (const conflicts::Band& band :
		 source.first(std::min(source.size(), bands.size()))) {
		bands[count++] = {band.from / units_per_half_tape,
						  band.to / units_per_half_tape,
						  radar_region(band.region)};
	}
	radar_set_tape(radar, tape, bands.data(), static_cast<uint32_t>(count));
}

void show_bands(const ViewState& model) {
	std::array<radar_track_band_t, RADAR_MAX_BANDS> bands{};
	size_t count = 0;
	for (const conflicts::Band& band : model.traffic.track_bands.first(
			 std::min(model.traffic.track_bands.size(), bands.size()))) {
		bands[count++] = {band.from, band.to, radar_region(band.region)};
	}
	radar_set_track_bands(radar, bands.data(), static_cast<uint32_t>(count));
	show_tape(RADAR_TAPE_ALTITUDE, model.traffic.altitude_bands,
			  conflicts::kAltitudeBandSpanFt);
	show_tape(RADAR_TAPE_SPEED, model.traffic.speed_bands, conflicts::kSpeedBandSpanKt);
}

void show_table(std::span<const Target> targets, size_t inside,
				const ViewState& model) {
	conflicts::Level highest = conflicts::Level::other;
	for (const Target& target : targets) {
		highest = std::max(highest, attention(target));
	}
	const bool scroll_on_escalation =
		highest > table_highest_level && highest >= conflicts::Level::advisory;
	if (scroll_on_escalation) {
		traffic_table_scroll_to_top(table);
	}
	table_highest_level = highest;

	targets =
		targets.first(std::min<size_t>(targets.size(), TRAFFIC_TABLE_MAX_ROWS));
	traffic_table_begin_rows(table, static_cast<uint32_t>(targets.size()),
							 static_cast<uint32_t>(inside));
	for (size_t i = 0; i < targets.size(); i++) {
		const Target& target = targets[i];
		char address[7]{};
		if (!target.callsign[0]) {
			(void)std::snprintf(address, sizeof(address), "%06X",
								static_cast<unsigned>(target.address));
		}
		const traffic_row_t row{
			.target_id = encode_row_id({target.address, target.source}),
			.title = target.callsign[0] ? target.callsign : address,
			.source = row_source(target.source),
			.level = static_cast<conflict_level_t>(target.level),
			.muted = target.muted,
			.own_ship_offered = target.own_ship_candidate,
			.relative_position_available =
				target.radar_position != RadarPosition::unknown,
			.relative_altitude_hundreds_ft =
				target.relative_altitude_hundreds_ft.value_or(0),
			.relative_altitude_unknown = !target.relative_altitude_hundreds_ft,
			.vertical_trend = static_cast<int8_t>(target.vertical_trend),
			.relative_bearing_deg = static_cast<int16_t>(target.bearing_deg),
			.distance_nm = target.distance_nm,
			.conflict_in_s =
				target.conflict_in_s.value_or(TRAFFIC_NO_CONFLICT),
		};
		traffic_table_set_row(table, static_cast<uint32_t>(i), &row);
	}
	char band[TRAFFIC_TABLE_BAND_SIZE];
	(void)std::snprintf(band, sizeof(band), "%s %u NM", lv_tr("beyond"),
						model.settings.radar_range_nm);
	traffic_table_set_band(table, band);
}
}

void create_traffic() {
	radar = lv_obj_find_by_name(home, "radar");
	table = lv_obj_find_by_name(home, "traffic");
	table_highest_level = conflicts::Level::other;
	traffic_table_set_action_cb(table, target_action);
}

void show_traffic(const ViewState& model) {
	lv_subject_set_int(subject_radar_range, model.settings.radar_range_nm);
	const bool fix = model.gnss.fix != adsbee::Fix::none;
	const size_t inside =
		fix ? std::min(model.traffic.inside, model.traffic.targets.size())
			: model.traffic.targets.size();
	if (fix) {
		show_radar(model.traffic.targets.first(inside), model.traffic.targets.subspan(inside),
				   model.settings.track_history);
	} else {
		show_radar({}, {}, model.settings.track_history);
	}
	const size_t rows =
		std::min(inside + MAX_BEYOND_ROWS, model.traffic.targets.size());
	show_table(model.traffic.targets.first(rows), inside, model);
	show_bands(model);
}
}

extern "C" {
void zoom_out_clicked(lv_event_t*) { display::screen::zoom(1); }
void zoom_in_clicked(lv_event_t*) { display::screen::zoom(-1); }
}
