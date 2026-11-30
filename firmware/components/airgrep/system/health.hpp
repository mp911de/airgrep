#pragma once

#include <cstddef>
#include <cstdint>

#include "adsbee/adsbee_protocol.hpp"
#include "charger/bq25798_i2c.hpp"
#include "charger/charge_target.hpp"
#include "power_mode.h"

namespace health {
enum : uint32_t {
	kRequiredI2cDeviceMissing = 1 << 0,
	kAdsbee = 1 << 1,
	kAdsbeeTimeout = 1 << 2,
	kGnss = 1 << 3,
	kGnssAntennaOpen = 1 << 4,
	kGnssBackupBattery = 1 << 5,
	kAntennaShort = 1 << 6,
	kChargerOvervoltage = 1 << 7,
	kChargerOverheated = 1 << 8,
	kBatteryOverheated = 1 << 9,
	kBatteryLow = 1 << 10,
	kBatteryCold = 1 << 11,
	kBarometer = 1 << 12,
	kGauge = 1 << 13,
	kUsbC = 1 << 14,
	kMemory = 1 << 15,
	kCpu = 1 << 16,
	kConflictEngine = 1 << 17,
};
constexpr uint32_t kFailures = kRequiredI2cDeviceMissing | kAdsbeeTimeout |
							   kGnss | kAntennaShort | kChargerOvervoltage |
							   kChargerOverheated | kBatteryOverheated |
							   kConflictEngine;

enum class Severity : uint8_t { ok, caution, failure };

constexpr Severity severity(uint32_t mask) {
	return mask & kFailures ? Severity::failure
		   : mask           ? Severity::caution
							: Severity::ok;
}

struct HealthInputs {
	int64_t now_us = 0;
	struct {
		int64_t expander_us = 0, charger_us = 0, gauge_us = 0, usb_c_us = 0,
				barometer_us = 0, gnss_us = 0;
	} last_update;
	adsbee::Link adsbee_link;
	bool expander_ready = false, charger_ready = false, gauge_ready = false,
		 usb_c_ready = false, barometer_ready = false, adsbee_ready = false;
	charger::Fault0 fault0{};
	charger::Fault1 fault1{};
	bool gnss_bbr = false;
	adsbee::AntennaStatus gnss_antenna = adsbee::AntennaStatus::unreported;
	bool target_decided = false;
	charger::ChargeStop stop = charger::ChargeStop::none;
	bool battery_low = false;
	bool battery_absent = false;
	size_t internal_free = 0, internal_total = 0, psram_free = 0,
		   psram_total = 0;
	bool cpu_high = false;
	bool conflict_engine_failed = false;
};

uint32_t evaluate_health(power_mode_t mode, const HealthInputs& s);
// True once every component the mode needs is ready, so a check after a mode
// change need not wait for the periodic one.
bool ready(power_mode_t mode, const HealthInputs& s);
void format(uint32_t mask, char* out, size_t size);
}
