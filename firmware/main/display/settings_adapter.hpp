#pragma once

#include <cstddef>
#include <cstdint>

#include "device.h"
#include "display/settings.hpp"
#include "settings/pending_write.hpp"

// The settings of this display in the settings storage of the device. A
// change on the screen is in use at once and reaches NVS
// settings::kWriteDelayUs after the last one, or when the device restarts or
// leaves the ON mode. A crash loses it.
namespace display {
struct Storage {
	EspErrorCode (*read)(const char* key, void* out, size_t size);
	EspErrorCode (*write)(const char* key, const void* blob, size_t size);
};

// The settings in use and the write that is pending for them. It takes the
// time from its caller and locks nothing.
class SettingsStore {
   public:
	constexpr SettingsStore(const char* key, Storage storage) noexcept
		: key_(key), storage_(storage) {}

	// Takes what is stored, or the defaults when that is not valid.
	void load() {
		uint8_t stored[sizeof(UiSettings)];
		settings_ = (storage_.read(key_, stored, sizeof stored) == 0
						 ? UiSettings::decode(stored)
						 : std::nullopt)
						.value_or(UiSettings{});
		pending_write_.cancel();
	}

	bool store_now(const UiSettings& settings) {
		if (!is_valid(settings) ||
			storage_.write(key_, &settings, sizeof settings) != 0) {
			return false;
		}
		settings_ = settings;
		pending_write_.cancel();
		return true;
	}

	bool use_and_store_later(const UiSettings& settings, int64_t now_us) {
		if (!is_valid(settings)) {
			return false;
		}
		settings_ = settings;
		pending_write_.write_later(now_us);
		return true;
	}

	void poll(int64_t now_us) {
		pending_write_.poll(now_us, [this] { return write(); });
	}

	bool flush() {
		return pending_write_.flush([this] { return write(); });
	}

	const UiSettings& settings() const { return settings_; }

   private:
	bool write() const {
		return storage_.write(key_, &settings_, sizeof settings_) == 0;
	}

	const char* key_;
	Storage storage_;
	UiSettings settings_{};
	settings::PendingWrite pending_write_;
};

// Loads the settings and joins the delayed writes of the device settings.
// Call once, after settings::init.
EspErrorCode start_settings();
// A task other than the event loop may call these two.
UiSettings settings_in_use();
bool store_settings(const UiSettings& settings);

void set_theme(Theme theme);
void set_track_history(bool on);
void set_symbol_style(SymbolStyle style);
void set_conflict_indicator(bool on);
void set_radar_range(uint8_t range_nm);
void set_brightness_mode(BrightnessMode mode);
// 1 to kBrightnessSteps, of the brightness mode in use on a display with or
// without a light sensor.
void set_brightness_step(uint8_t step, bool light_sensor);
}
