#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "battery/max17048_i2c.hpp"
#include "charger/bq25798_i2c.hpp"
#include "daidalus/detection.hpp"
#include "display/view_state.hpp"
#include "events/events.hpp"
#include "i2c_expander/tca9534_i2c.hpp"
#include "system/power_mode.h"
#include "tz/tz_lookup.h"
#include "wifi/wifi_protocol.hpp"

namespace display {
struct Clock {
	uint8_t hour = 0, minute = 0;
	char zone_abbreviation[8] = {};

	bool operator==(const Clock&) const = default;
};

struct TimeZones {
	bool automatic = true;
	const char* in_use = "";
	const char* detected = "";
	std::span<const Zone> zones;
};

void list_zones(const tz_table& table, int64_t utc_s, std::vector<Zone>& zones);

struct ConflictResults {
	std::span<const conflicts::AlertingResult> alerting_results;
	std::span<const conflicts::Band> track_bands = {}, altitude_bands = {},
									 speed_bands = {};
};

struct ViewInputs {
	const battery::StateData& battery;
	const charger::StateData& charger;
	const expander::StateData& expander;
	const wifi::StateData& wifi;

	uint32_t health = 0;
	std::optional<uint8_t> busiest_core_percent;
	power_mode_t mode = POWER_MODE_ON;
	bool starting = false;
	bool installing = false;
	const char* device_name = "";
	const char* version = "";
	const char* device_id = "";
	uint32_t greeting = 0;
	std::span<const License> licenses;
};

enum class ExclusionReason : uint8_t {
	no_report,
	own_ship,
	no_position,
	altitude_filter
};

struct RelativeTarget {
	std::optional<ExclusionReason> exclusion_reason{};
	std::optional<traffic::RelativePosition> position{};
	std::optional<int32_t> relative_altitude_ft{};
	std::optional<conflicts::Conflict> conflict{};
};

inline std::optional<events::Barometer> usable_reading(
	const barometer::StateData& barometer, int64_t now_us) {
	if (barometer.status != Status::ok ||
		!state_usable(barometer.updated_us, now_us)) {
		return std::nullopt;
	}
	return events::Barometer{barometer.pressure_hpa, barometer.temperature_c,
							 barometer.altitude_m};
}

class Model {
   public:
	explicit Model(std::span<Target> targets) : targets_(targets) {}

	void update(const adsbee::GnssPosition& position);
	void update(std::optional<events::Barometer> reading);
	void update(const UiSettings& settings);
	void update(const settings::Settings& device_settings);
	void update(std::span<const traffic::Tracked> traffic);
	void update(const adsbee::StateData& gnss_receiver, int64_t now_us);
	void update(const ConflictResults& results);
	void update(const Clock& clock);
	void update(const TimeZones& time_zones);
	void update(const ViewInputs& inputs);

	const ViewState& view_state();

	RelativeTarget relate_to_own_ship(size_t traffic_index);

   private:
	struct Placement {
		std::optional<traffic::RelativePosition> position;
		Target tail_and_prediction;
	};

	void place_traffic();

	std::span<Target> targets_;
	ViewState view_state_;
	adsbee::GnssPosition own_position_;
	std::optional<events::Barometer> pressure_reading_;
	std::span<const traffic::Tracked> traffic_;
	std::vector<Placement> placement_of_report_;
	bool placement_stale_ = false;
	ConflictResults conflicts_;
	std::vector<traffic::TargetId> targets_inside_ring_;
};
}
