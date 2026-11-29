#include "conflicts.hpp"

#include <algorithm>
#include <tuple>
#include <vector>

namespace remote {
namespace {
std::vector<traffic::TargetId> evaluated_targets(
	const conflicts::ConflictInput& input) {
	std::vector<traffic::TargetId> ids(traffic::kListed);
	ids.resize(input.evaluated_targets(ids));
	return ids;
}
}

bool same_conflicts(const conflicts::StateData& before,
					const conflicts::StateData& after, bool show_bands) {
	const auto threat = [](const conflicts::AlertingResult& result) {
		return std::tie(result.target.address, result.target.source,
						result.conflict.level,
						result.conflict.enters_corrective_volume);
	};
	if (!std::ranges::is_permutation(
			std::span(before.results).first(before.result_count),
			std::span(after.results).first(after.result_count), {}, threat,
			threat)) {
		return false;
	}
	const auto band = [](const conflicts::Band& b) {
		return std::tie(b.from, b.to, b.region);
	};
	return !show_bands ||
		   std::ranges::equal(
			   before.bands, after.bands,
			   [&](const conflicts::Bands& a, const conflicts::Bands& b) {
				   return std::ranges::equal(a.intervals(), b.intervals(), {},
											 band, band);
			   });
}

struct Conflicts::ConflictSnapshot {
	adsbee::StateData adsbee;
	barometer::StateData barometer;
	std::vector<traffic::Tracked> traffic;
	int64_t now_us;
	uint32_t own_address;
	bool indicator, fixed;
	std::vector<traffic::TargetId> evaluated;
};

void Conflicts::alert(const conflicts::ConflictInput& sources, bool indicator) {
	const bool fixed = sources.adsbee.gnss_at(sources.now_us).position.fix !=
					   adsbee::Fix::none;
	auto evaluated = evaluated_targets(sources);
	const std::scoped_lock lock(mutex_);
	if (latest_) {
		const bool same_traffic =
			std::ranges::is_permutation(latest_->evaluated, evaluated);
		const bool own_changed = latest_->own_address != sources.own_address;
		if (sources.now_us / 1'000'000 == latest_->now_us / 1'000'000 &&
			fixed == latest_->fixed && indicator == latest_->indicator &&
			!own_changed && same_traffic) {
			return;
		}
		const auto removed = [&](const conflicts::AlertingResult& result) {
			return std::ranges::find(evaluated, result.target) ==
				   evaluated.end();
		};
		if (own_changed || (!fixed && latest_->fixed) ||
			(!same_traffic &&
			 std::ranges::any_of(
				 std::span(state_.results).first(state_.result_count),
				 removed))) {
			state_.result_count = 0;
			state_.bands = {};
			taken_ = false;
		}
		if (!indicator && state_.indicator) {
			state_.indicator = false;
			state_.bands = {};
			taken_ = false;
		}
	}
	latest_ = std::make_shared<ConflictSnapshot>(
		ConflictSnapshot{sources.adsbee,
						 sources.barometer,
						 {sources.traffic.begin(), sources.traffic.end()},
						 sources.now_us,
						 sources.own_address,
						 indicator,
						 fixed,
						 std::move(evaluated)});
	loop_.submit([this, snapshot = latest_] { alerting(snapshot); });
}

bool Conflicts::take_latest(conflicts::StateData& state) {
	const std::scoped_lock lock(mutex_);
	if (taken_) {
		return false;
	}
	state = state_;
	taken_ = true;
	return true;
}

void Conflicts::publish(bool complete) {
	const std::scoped_lock lock(mutex_);
	if (active_ != latest_ ||
		(!complete && state_.update_count &&
		 state_.engine_failures == work_.engine_failures &&
		 same_conflicts(state_, work_, false))) {
		return;
	}
	state_ = work_;
	taken_ = false;
}

void Conflicts::alerting(std::shared_ptr<const ConflictSnapshot> snapshot) {
	active_ = std::move(snapshot);
	const conflicts::ConflictInput sources{active_->adsbee, active_->traffic,
										   active_->barometer, active_->now_us,
										   active_->own_address};
	const auto skipped = work_.band_updates_skipped;
	const bool follow = monitor_.alert(sources, active_->indicator, work_) ==
						conflicts::BandSchedule::schedule;
	// An unchanged encounter keeps its completed guidance until all three
	// guides are ready.
	publish(!follow && work_.band_updates_skipped == skipped);
	if (follow) {
		loop_.submit([this] {
			// A later alert can run first. The monitor then calculates all
			// guides against that latest detector state on this same loop.
			for (size_t guide = 0; guide < conflicts::kGuided; guide++) {
				monitor_.calculate_bands(guide, work_);
			}
			publish(true);
		});
	}
}
}
