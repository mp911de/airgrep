#include "display_model.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <optional>
#include <tuple>
#include <vector>

#include "device.h"
#include "earth/great_circle.hpp"
#include "earth/units.hpp"
#include "traffic/traffic_table.hpp"
#include "tz/tz_rule.hpp"

namespace display {
namespace {
using conflicts::Level;

constexpr Mode screen_mode(power_mode_t power, bool starting, bool installing) {
	if (installing) {
		return Mode::installing;
	}
	if (power == POWER_MODE_OFF) {
		return Mode::off;
	}
	if (starting) {
		return Mode::starting;
	}
	return power == POWER_MODE_CHARGER ? Mode::charger : Mode::on;
}

int rank(const Target& target) {
	return target.muted || target.level < Level::advisory ? 2
		   : target.level == Level::alert                 ? 0
														  : 1;
}

bool before(const Target& a, const Target& b) {
	const auto key = [](const Target& target) {
		return std::tuple(target.radar_position != RadarPosition::inside_ring,
						  rank(target), target.distance_nm, target.address,
						  target.source);
	};
	return key(a) < key(b);
}

std::optional<uint16_t> minutes(battery::OptionalFloat hours) {
	if (hours.valid != 1 || !(hours.value >= 0)) {
		return std::nullopt;
	}
	// To the nearest minute: 250 minutes arrive as 4.1666665 hours.
	return static_cast<uint16_t>(
		std::min(hours.value * 60.0f + 0.5f, float{UINT16_MAX}));
}

uint16_t degrees(float value) {
	const float turned = std::fmod(value, 360.0f);
	return static_cast<uint16_t>(
			   std::lround(turned < 0 ? turned + 360.0f : turned)) %
		   360;
}

Offset offset(float own_track_deg, traffic::RelativePosition position) {
	const float turned = (position.true_bearing_deg - own_track_deg) *
						 earth::radians_per_degree<float>;
	return {position.distance_nm * std::sin(turned),
			position.distance_nm * std::cos(turned)};
}

void track(const traffic::Tracked& tracked, const adsbee::GnssPosition& own,
		   traffic::RelativePosition position, Target& out) {
	static_assert(kTailSamples >= traffic::kHistorySeconds);
	const traffic::Target& report = tracked.target;
	float latitude = report.latitude, longitude = report.longitude;
	Offset place{};
	for (const traffic::Position& was : tracked.past) {
		if (was.sample == traffic::Sample::none ||
			!(was.valid_fields & traffic::kFlagPosition)) {
			break;
		}
		if (!was.is_at(latitude, longitude)) {
			latitude = was.latitude;
			longitude = was.longitude;
			const auto [distance, bearing] = earth::great_circle(
				own.latitude, own.longitude, latitude, longitude);
			place = offset(own.track_deg, {distance, bearing});
		} else if (out.tail_count == 0) {
			place = offset(own.track_deg, position);
		}
		if (!std::isfinite(place.right_nm) || !std::isfinite(place.ahead_nm)) {
			break;
		}
		out.tail[out.tail_count++] = place;
	}
	out.predicted = report.direction_valid && report.speed_valid &&
					report.speed_kt >= conflicts::minimum_track_speed_kt &&
					std::isfinite(report.track_deg);
	if (out.predicted) {
		out.speed_kt = static_cast<uint16_t>(report.speed_kt);
		out.turn_dps = traffic::turn_rate_dps(tracked);
	}
}

// A filter of 0 ft passes every Target. A Target of unknown relative altitude
// passes. A Target in conflict passes.
bool passes_altitude_filter(std::optional<int32_t> relative_altitude_ft,
							uint16_t filter_ft, Level level) {
	return conflicts::in_conflict(level) ||
		   !(filter_ft && relative_altitude_ft &&
			 std::abs(int64_t{*relative_altitude_ft}) > filter_ft);
}

// A Target closer to the ring than half the hysteresis width keeps the side
// it was on.
bool inside_ring(float distance_nm, uint8_t range_nm, bool was_inside) {
	constexpr float hysteresis_width_nm = 0.2f;
	return distance_nm <= static_cast<float>(range_nm) +
							  (was_inside ? hysteresis_width_nm / 2
										  : -hysteresis_width_nm / 2);
}

// A Target the conflict engine did not evaluate gets a marker when the own
// ship could lose well clear to it at rest.
bool shows_beyond_ring_marker(const RelativeTarget& target,
							  float own_groundspeed_kt) {
	if (target.conflict) {
		return conflicts::in_conflict(target.conflict->level) ||
			   target.conflict->enters_corrective_volume;
	}
	return target.position &&
		   conflicts::can_lose_well_clear_to_target_at_rest(
			   target.position->distance_nm, own_groundspeed_kt,
			   target.relative_altitude_ft);
}

Target build_target(const traffic::Target& report,
					const RelativeTarget& relative,
					RadarPosition radar_position,
					const adsbee::GnssPosition& own) {
	Target out{};
	out.radar_position = radar_position;
	out.show_beyond_ring_marker =
		radar_position == RadarPosition::beyond_ring &&
		shows_beyond_ring_marker(relative, own.speed_kt);
	std::memcpy(out.callsign, report.callsign,
				std::min(sizeof out.callsign, sizeof report.callsign));
	out.callsign[sizeof out.callsign - 1] = '\0';
	out.address = report.address;
	out.source = report.source;
	out.kind = report.kind();
	out.muted = report.muted;

	if (relative.relative_altitude_ft) {
		out.relative_altitude_hundreds_ft = std::clamp<int32_t>(
			*relative.relative_altitude_ft / 100, INT16_MIN, INT16_MAX);
	}
	out.vertical_trend = report.vertical_trend();
	if (relative.position) {
		auto [distance, bearing] = *relative.position;
		out.distance_nm = distance;
		out.bearing_deg = degrees(bearing - own.track_deg);
		out.track_valid = report.direction_valid;
		out.track_deg = degrees(report.track_deg - own.track_deg);
		out.own_ship_candidate =
			relative.relative_altitude_ft &&
			conflicts::near_own_ship(distance, *relative.relative_altitude_ft);
		if (relative.conflict) {
			out.level = relative.conflict->level;
			out.conflict_in_s = relative.conflict->within_s;
		}
	}
	return out;
}
}

void list_zones(const tz_table& table, int64_t utc_s,
				std::vector<Zone>& zones) {
	zones.clear();
	for (uint16_t zone = 1; zone < tz_zone_count(&table); zone++) {
		zones.push_back(
			{tz_name(&table, zone),
			 static_cast<int16_t>(
				 tz::local_time(tz_posix(&table, zone), utc_s).east_s / 60)});
	}
}

void Model::update(const adsbee::GnssPosition& position) {
	own_position_ = position;
	placement_stale_ = true;
}

void Model::update(std::optional<events::Barometer> reading) {
	pressure_reading_ = reading;
}

void Model::update(const UiSettings& settings) {
	const bool tracks_changed =
		settings.track_history != view_state_.settings.track_history;
	view_state_.settings = settings;
	if (tracks_changed) {
		placement_stale_ = true;
	}
}

void Model::update(std::span<const traffic::Tracked> traffic) {
	traffic_ = traffic;
	placement_stale_ = true;
}

void Model::place_traffic() {
	if (!placement_stale_) {
		return;
	}
	placement_stale_ = false;
	const adsbee::GnssPosition& own = own_position_;
	const bool fix = own.fix != adsbee::Fix::none;
	placement_of_report_.resize(traffic_.size());
	for (size_t i = 0; i < traffic_.size(); i++) {
		const traffic::Target& report = traffic_[i].target;
		Placement& placement = placement_of_report_[i];
		placement = {};
		const std::optional<traffic::RelativePosition> position =
			fix ? traffic::relative_position(report, own.latitude,
											 own.longitude)
				: std::nullopt;
		if (!position || !std::isfinite(position->distance_nm) ||
			!std::isfinite(position->true_bearing_deg)) {
			continue;
		}
		placement.position = position;
		if (view_state_.settings.track_history) {
			track(traffic_[i], own, *position, placement.tail_and_prediction);
		}
	}
}

void Model::update(const adsbee::StateData& gnss_receiver, int64_t now_us) {
	const adsbee::Gnss& gnss = gnss_receiver.gnss_at(now_us);
	view_state_.satellites =
		static_cast<uint8_t>(std::max<int8_t>(gnss.satellites_used, 0));
	view_state_.gnss_signal_quality = gnss.signal_quality();
	view_state_.antenna = gnss.reported_antenna();
}

void Model::update(const ConflictResults& results) { conflicts_ = results; }

void Model::update(const Clock& clock) {
	view_state_.hour = clock.hour;
	view_state_.minute = clock.minute;
	view_state_.zone_abbreviation = clock.zone_abbreviation;
}

void Model::update(const TimeZones& time_zones) {
	view_state_.time_zone_automatic = time_zones.automatic;
	view_state_.zone = time_zones.in_use;
	view_state_.zone_detected = time_zones.detected;
	view_state_.zones = time_zones.zones;
}

void Model::update(const ViewInputs& inputs) {
	const bool charging = inputs.battery.rate > 0;
	const auto duration = minutes(inputs.battery.charge_duration_hours);
	view_state_.mode =
		screen_mode(inputs.mode, inputs.starting, inputs.installing);
	view_state_.device_name = inputs.device_name;
	view_state_.version = inputs.version;
	view_state_.greeting_seed = inputs.greeting;
	view_state_.device_id = inputs.device_id;
	view_state_.battery =
		inputs.charger.battery_status(inputs.battery.battery());
	view_state_.battery_percent = static_cast<uint8_t>(
		std::clamp(std::lround(inputs.battery.soc), 0L, 100L));
	view_state_.health_bits = inputs.health;
	view_state_.busiest_core_percent = inputs.busiest_core_percent;
	view_state_.wifi_on = inputs.wifi.slider_enabled;
	view_state_.muted = inputs.expander.input.mute;
	view_state_.wifi_network = inputs.wifi.reported_known
								   ? inputs.wifi.last_reported_config.ssid
								   : inputs.device_id;
	view_state_.wifi_password = inputs.wifi.reported_known
									? inputs.wifi.last_reported_config.password
									: "";
	view_state_.battery_remaining_min = charging ? std::nullopt : duration;
	view_state_.battery_to_full_min = charging ? duration : std::nullopt;
	view_state_.licenses = inputs.licenses;
}

void Model::update(const settings::Settings& device_settings) {
	view_state_.altitude_filter_ft = device_settings.altitude_filter_ft;
	view_state_.own_address = device_settings.own_address;
	view_state_.own_callsign = device_settings.own_callsign;
}

RelativeTarget Model::relate_to_own_ship(size_t traffic_index) {
	place_traffic();
	const traffic::Target& report = traffic_[traffic_index].target;
	const bool fix = own_position_.fix != adsbee::Fix::none;
	RelativeTarget relative;
	if (!report.last_seen_us) {
		relative.exclusion_reason = ExclusionReason::no_report;
		return relative;
	}
	relative.relative_altitude_ft = conflicts::relative_altitude_ft(
		report,
		pressure_reading_ ? std::optional(pressure_reading_->altitude_m)
						  : std::nullopt,
		own_position_);
	if (report.address == view_state_.own_address) {
		relative.exclusion_reason = ExclusionReason::own_ship;
		return relative;
	}
	if (fix) {
		relative.position = placement_of_report_[traffic_index].position;
		if (!relative.position) {
			relative.exclusion_reason = ExclusionReason::no_position;
			return relative;
		}
	}
	const traffic::TargetId id{report.address, report.source};
	for (const conflicts::AlertingResult& result :
		 conflicts_.alerting_results) {
		if (result.target.address == id.address &&
			result.target.source == id.source) {
			relative.conflict = result.conflict;
			break;
		}
	}
	if (!passes_altitude_filter(
			relative.relative_altitude_ft, view_state_.altitude_filter_ft,
			relative.conflict ? relative.conflict->level : Level::other)) {
		relative.exclusion_reason = ExclusionReason::altitude_filter;
	}
	return relative;
}

const ViewState& Model::view_state() {
	const std::span<Target> targets = targets_;
	const adsbee::GnssPosition& gnss = own_position_;
	const UiSettings& settings = view_state_.settings;
	const bool fix = gnss.fix != adsbee::Fix::none;
	const bool show_tracks = fix && settings.track_history;
	size_t count = 0;
	for (size_t i = 0; i < traffic_.size(); i++) {
		const traffic::Tracked& tracked = traffic_[i];
		// Without a fix the Targets have no order, so a full list stays as
		// it is.
		if (count == targets.size() && (!fix || targets.empty())) {
			break;
		}
		const RelativeTarget relative = relate_to_own_ship(i);
		if (relative.exclusion_reason) {
			continue;
		}
		RadarPosition radar_position = RadarPosition::unknown;
		if (relative.position) {
			const bool was_inside = std::ranges::any_of(
				targets_inside_ring_, [&](const traffic::TargetId& member) {
					return member.address == tracked.target.address &&
						   member.source == tracked.target.source;
				});
			radar_position = inside_ring(relative.position->distance_nm,
										 settings.radar_range_nm, was_inside)
								 ? RadarPosition::inside_ring
								 : RadarPosition::beyond_ring;
		}
		const Target target =
			build_target(tracked.target, relative, radar_position, gnss);
		size_t slot = count;
		if (count < targets.size()) {
			++count;
		} else {
			const auto lowest_priority =
				std::ranges::max_element(targets, before);
			if (!before(target, *lowest_priority)) {
				continue;
			}
			slot = static_cast<size_t>(lowest_priority - targets.begin());
		}
		targets[slot] = target;
		if (show_tracks && !target.muted && relative.position &&
			radar_position == RadarPosition::inside_ring) {
			const Target& placed = placement_of_report_[i].tail_and_prediction;
			Target& shown = targets[slot];
			shown.tail_count = placed.tail_count;
			std::ranges::copy(placed.tail, shown.tail);
			shown.predicted = placed.predicted;
			shown.speed_kt = placed.speed_kt;
			shown.turn_dps = placed.turn_dps;
		}
	}
	const std::span<Target> traffic = targets.first(count);
	if (fix) {
		std::ranges::sort(traffic, before);
	}
	const size_t inside = static_cast<size_t>(std::ranges::count(
		traffic, RadarPosition::inside_ring, &Target::radar_position));
	targets_inside_ring_.clear();
	for (const Target& member : traffic.first(inside)) {
		targets_inside_ring_.push_back({member.address, member.source});
	}

	view_state_.fix = gnss.fix;
	view_state_.alert = std::ranges::any_of(traffic, [](const Target& target) {
		return target.level == Level::alert && !target.muted;
	});
	view_state_.traffic = traffic;
	view_state_.traffic_inside = inside;

	const bool show_bands = settings.conflict_indicator && fix;
	view_state_.track_bands = show_bands ? conflicts_.track_bands
										 : std::span<const conflicts::Band>{};
	view_state_.altitude_bands = show_bands
									 ? conflicts_.altitude_bands
									 : std::span<const conflicts::Band>{};
	view_state_.speed_bands = show_bands ? conflicts_.speed_bands
										 : std::span<const conflicts::Band>{};
	return view_state_;
}
}
