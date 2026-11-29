#include <algorithm>
#include <bitset>
#include <cmath>
#include <concepts>
#include <exception>
#include <string>

#include "Daidalus.h"
#include "conflicts/conflicts.hpp"
#include "conflicts/limits.hpp"
#include "conflicts/traffic_filter.hpp"
#include "earth/units.hpp"

namespace conflicts {
namespace {
using larcfm::Daidalus;
using larcfm::real;

constexpr auto kMetresPerFoot = static_cast<real>(earth::metres_per_foot);
constexpr auto kMetresPerSecondPerKnot =
	static_cast<real>(earth::metres_per_second_per_knot);
constexpr auto kMetresPerSecondPerFpm =
	static_cast<real>(earth::metres_per_second_per_fpm);

real to_si(std::floating_point auto value, real unit) {
	return static_cast<real>(value) * unit;
}

float from_si(real value, real unit) {
	return static_cast<float>(value / unit);
}

Level to_level(int alert_level) {
	switch (alert_level) {
		case 1:
			return Level::proximate;
		case 2:
			return Level::advisory;
		default:
			return Level::alert;
	}
}

struct GuideBands {
	int (Daidalus::*length)();
	larcfm::Interval (Daidalus::*stretch)(int);
	larcfm::BandsRegion::Region (Daidalus::*region)(int);
	real unit;
};

GuideBands bands_of(Guide guide) {
	switch (guide) {
		case Guide::track:
			return {&Daidalus::horizontalDirectionBandsLength,
					&Daidalus::horizontalDirectionIntervalAt,
					&Daidalus::horizontalDirectionRegionAt,
					earth::radians_per_degree<real>};
		case Guide::ground_speed:
			return {&Daidalus::horizontalSpeedBandsLength,
					&Daidalus::horizontalSpeedIntervalAt,
					&Daidalus::horizontalSpeedRegionAt,
					kMetresPerSecondPerKnot};
		case Guide::vertical_speed:
			return {&Daidalus::verticalSpeedBandsLength,
					&Daidalus::verticalSpeedIntervalAt,
					&Daidalus::verticalSpeedRegionAt, kMetresPerSecondPerFpm};
		case Guide::altitude:
			return {&Daidalus::altitudeBandsLength,
					&Daidalus::altitudeIntervalAt, &Daidalus::altitudeRegionAt,
					kMetresPerFoot};
	}
}

bool to_band_region(larcfm::BandsRegion::Region from, BandRegion& region) {
	using larcfm::BandsRegion;
	switch (from) {
		case BandsRegion::FAR:
			region = BandRegion::preventive;
			return true;
		case BandsRegion::MID:
			region = BandRegion::corrective;
			return true;
		case BandsRegion::NEAR:
			region = BandRegion::warning;
			return true;
		case BandsRegion::RECOVERY:
			region = BandRegion::recovery;
			return true;
		default:
			return false;
	}
}

larcfm::Position position(const Flight& flight) {
	return larcfm::Position::mkLatLonAlt(
		to_si(flight.latitude_deg, earth::radians_per_degree<real>),
		to_si(flight.longitude_deg, earth::radians_per_degree<real>),
		to_si(flight.altitude_ft, kMetresPerFoot));
}

larcfm::Velocity velocity(const Flight& flight) {
	return larcfm::Velocity::mkTrkGsVs(
		to_si(flight.true_track_deg, earth::radians_per_degree<real>),
		to_si(flight.groundspeed_kt, kMetresPerSecondPerKnot),
		to_si(flight.vertical_fpm, kMetresPerSecondPerFpm));
}

std::string identifier(const Flight& flight) {
	return std::to_string(flight.id);
}
}

struct ConflictEngine::Engine {
	Engine() {
		daidalus.set_DO_365B();
		// DO-365B gives its preventive level, the first, no region.
		larcfm::Alerter alerter = daidalus.getAlerterAt(1);
		larcfm::AlertThresholds preventive = alerter.getLevel(1);
		preventive.setRegion(larcfm::BandsRegion::FAR);
		alerter.setLevel(1, preventive);
		daidalus.clearAlerters();
		daidalus.addAlerter(alerter);

		daidalus.setHorizontalDirectionStep(
			to_si(kTrackStepDeg, earth::radians_per_degree<real>));
		daidalus.setHorizontalSpeedStep(
			to_si(kSpeedStepKt, kMetresPerSecondPerKnot));
		daidalus.setMinHorizontalSpeed(
			to_si(kMinSpeedKt, kMetresPerSecondPerKnot));
		daidalus.setMaxHorizontalSpeed(
			to_si(kMaxSpeedKt, kMetresPerSecondPerKnot));
		daidalus.setBelowRelativeHorizontalSpeed(
			to_si(kSpeedBandSpanKt, kMetresPerSecondPerKnot));
		daidalus.setAboveRelativeHorizontalSpeed(
			to_si(kSpeedBandSpanKt, kMetresPerSecondPerKnot));
		daidalus.setVerticalSpeedStep(
			to_si(kVerticalStepFpm, kMetresPerSecondPerFpm));
		daidalus.setMinVerticalSpeed(
			to_si(-kMaxVerticalSpeedFpm, kMetresPerSecondPerFpm));
		daidalus.setMaxVerticalSpeed(
			to_si(kMaxVerticalSpeedFpm, kMetresPerSecondPerFpm));
		daidalus.setAltitudeStep(to_si(kAltitudeStepFt, kMetresPerFoot));
		daidalus.setMinAltitude(to_si(kMinAltitudeFt, kMetresPerFoot));
		daidalus.setBelowRelativeAltitude(
			to_si(kAltitudeBandSpanFt, kMetresPerFoot));
		daidalus.setAboveRelativeAltitude(
			to_si(kAltitudeBandSpanFt, kMetresPerFoot));
		daidalus.setRecoveryStabilityTime(to_si(kRecoveryStableS, 1));
	}

	// Loads one step: the own ship and count flights, each from flight_at.
	// on_loaded sees each flight DAIDALUS took, with its index there.
	// setOwnshipState clears the traffic list. Departed IDs are removed
	// first, so their alert history is forgotten while continuing flights
	// keep theirs.
	void load(const Flight& own, size_t count, auto flight_at, auto on_loaded) {
		std::bitset<kMaxAlertTargets> retained;
		for (size_t n = 0; n < count; ++n) {
			const Flight& flight = flight_at(n);
			const int index = daidalus.aircraftIndex(identifier(flight));
			if (index > 0 && !position(flight).isInvalid() &&
				!velocity(flight).isInvalid()) {
				retained.set(static_cast<size_t>(index - 1));
			}
		}
		for (int i = daidalus.lastTrafficIndex(); i > 0; --i) {
			if (!retained.test(static_cast<size_t>(i - 1))) {
				daidalus.removeTrafficAircraft(
					daidalus.getAircraftStateAt(i).getId());
			}
		}
		daidalus.setOwnshipState("own", position(own), velocity(own),
								 static_cast<real>(own.time_s));
		for (size_t n = 0; n < count; ++n) {
			const Flight& flight = flight_at(n);
			const int index = daidalus.addTrafficState(
				identifier(flight), position(flight), velocity(flight),
				static_cast<real>(flight.time_s));
			if (index > 0) {
				on_loaded(n, index);
			}
		}
	}

	Daidalus daidalus;
};

ConflictEngine::ConflictEngine()
	: alerting_(std::make_unique<Engine>()),
	  banding_(std::make_unique<Engine>()) {}
ConflictEngine::~ConflictEngine() = default;

void ConflictEngine::detect(const Flight& own, std::span<const Flight> traffic,
							std::span<Conflict> results) {
	std::ranges::fill(results, Conflict{});
	std::array<uint16_t, kMaxAlertTargets> alert_targets{};
	const size_t count = filter_traffic(
		own, traffic.first(std::min(traffic.size(), results.size())),
		alert_targets);
	const auto flight_at = [&](size_t n) -> const Flight& {
		return traffic[alert_targets[n]];
	};
	own_ = own;
	band_traffic_count_ = std::min(count, band_traffic_.size());
	for (size_t n = 0; n < band_traffic_count_; n++) {
		band_traffic_[n] = flight_at(n);
	}
	band_traffic_loaded_ = false;
	Daidalus& daidalus = alerting_->daidalus;
	try {
		alerting_->load(own, count, flight_at, [&](size_t n, int index) {
			Conflict& conflict = results[alert_targets[n]];
			conflict.enters_corrective_volume =
				std::isfinite(daidalus.timeToCorrectiveVolume(index));
			const int level = daidalus.alertLevel(index);
			if (level <= 0) {
				return;
			}
			const real begins =
				daidalus.violationOfAlertThresholds(index, level).getTimeIn();
			conflict.level = to_level(level);
			conflict.within_s = std::isfinite(begins)
									? static_cast<uint16_t>(std::clamp<real>(
										  begins, 0, UINT16_MAX))
									: 0;
		});
		if (!daidalus.hasError()) {
			return;
		}
		keep_error(daidalus.getMessageNoClear());
	} catch (const std::exception& error) {
		keep_error(error.what());
	}
	std::ranges::fill(results, Conflict{});
	alerting_ = std::make_unique<Engine>();
	failures_++;
}

// DAIDALUS joins the messages of its error logs with "; " and ends each one
// with a newline.
void ConflictEngine::keep_error(std::string_view message) {
	message.remove_prefix(
		std::min(message.find_first_not_of("; \n"), message.size()));
	message =
		message.substr(0, std::min(message.find('\n'), error_.size() - 1));
	error_[message.copy(error_.data(), message.size())] = '\0';
}

size_t ConflictEngine::bands(Guide guide, std::span<Band> results) {
	Daidalus& daidalus = banding_->daidalus;
	const GuideBands of = bands_of(guide);
	size_t count = 0;
	try {
		if (!band_traffic_loaded_) {
			banding_->load(
				own_, band_traffic_count_,
				[&](size_t n) -> const Flight& { return band_traffic_[n]; },
				[](size_t, int) {});
			band_traffic_loaded_ = true;
		}
		const int length = (daidalus.*of.length)();
		for (int i = 0; i < length && count < results.size(); i++) {
			const larcfm::Interval stretch = (daidalus.*of.stretch)(i);
			Band& band = results[count];
			if (to_band_region((daidalus.*of.region)(i), band.region)) {
				band.from = from_si(stretch.low, of.unit);
				band.to = from_si(stretch.up, of.unit);
				count++;
			}
		}
		if (!daidalus.hasError()) {
			return count;
		}
		keep_error(daidalus.getMessageNoClear());
	} catch (const std::exception& error) {
		keep_error(error.what());
	}
	banding_ = std::make_unique<Engine>();
	band_traffic_loaded_ = false;
	failures_++;
	return 0;
}
}
