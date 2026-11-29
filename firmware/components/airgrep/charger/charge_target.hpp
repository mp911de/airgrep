#pragma once

#include <cstddef>
#include <cstdint>

namespace charger {
// ILIM_HIZ divider, docs/firmware.md: the input limit while EN_EXTILIM is set.
inline constexpr int kHardwareInputLimitMa = 1500;

enum class ControlMode : uint8_t { automatic, manual };
constexpr size_t control_mode_count =
	static_cast<size_t>(ControlMode::manual) + 1;
enum class Supply : uint8_t { none, waiting, usb_c, detection };
constexpr size_t supply_count = static_cast<size_t>(Supply::detection) + 1;
enum class ChargeStop : uint8_t {
	none,
	cold,
	hot,
	overvoltage,
	no_battery,
	locked
};
constexpr size_t charge_stop_count =
	static_cast<size_t>(ChargeStop::locked) + 1;

struct TargetState {
	ControlMode mode = ControlMode::automatic;
	bool target_available = false;
	Supply supply = Supply::none;
	uint8_t detected_vbus_type = 0;
	int64_t vbus_elapsed_us = 0;
	unsigned input_ma = 0;  // 0 leaves IINDPM to the charger's detection
	bool hardware_limit = true;
	unsigned charge_ma = 0;
	bool charge_enabled = false;
	ChargeStop stop = ChargeStop::none;
	unsigned thermal_limit_c = 0;
};
}
