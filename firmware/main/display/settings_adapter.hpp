#pragma once

#include <cstddef>
#include <cstdint>

#include "device.h"
#include "display/settings.hpp"
#include "settings/pending_write.hpp"

namespace display {
struct Storage {
	EspErrorCode (*read)(const char* key, void* out, size_t size);
	EspErrorCode (*write)(const char* key, const void* blob, size_t size);
};

class SettingsStore {
   public:
	constexpr SettingsStore(const char* key, Storage storage) noexcept
		: key_(key), storage_(storage) {}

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

EspErrorCode start_settings();
UiSettings settings_in_use();
bool store_settings(const UiSettings& settings);

void set_theme(Theme theme);
void set_track_history(bool on);
void set_symbol_style(SymbolStyle style);
void set_conflict_indicator(bool on);
void set_radar_range(uint8_t range_nm);
void set_brightness_mode(BrightnessMode mode);
void set_brightness_step(uint8_t step, bool light_sensor);
void set_pressure_unit(PressureUnit unit);
}
