#pragma once

#include "esp_err.h"
#include "settings_model.hpp"

// Persistent settings: one versioned struct in NVS, a RAM copy for readers on
// any task. Writes happen on the caller's task and block for the NVS commit.
// A display stores a struct of its own under its own key.
//
// A change a user makes on a screen is in use at once and reaches NVS
// kWriteDelayUs after the last one, or when the device restarts or leaves the
// ON mode. A crash loses it. A Command writes at once.
namespace settings {
inline constexpr char kNvsNamespace[] = "airgrep";

struct Status {
	bool loaded = false;  // the RAM copy came from NVS, otherwise defaults
	uint16_t stored_version =
		0;  // version found in NVS, 0 when absent or unreadable
	esp_err_t last_error = ESP_OK;
};

// Initializes NVS, loads the blob, applies the time zone. A blob that does
// not decode is replaced by the defaults.
esp_err_t init();
Settings copy();
Status status();
// The Command. Switching tz_detect off keeps the detected zone, as on a screen.
esp_err_t set(const char* name, const char* value);
esp_err_t reset();

// The changes of a screen. ESP_ERR_INVALID_ARG for a value the settings do not
// take, nothing changes then.
// 0 to kMaxAltitudeFilterFt, 0 filters nothing.
esp_err_t set_altitude_filter(uint16_t feet);
// Off keeps the detected zone as the chosen zone.
esp_err_t set_tz_detect(bool on);
esp_err_t set_zone(const char* zone);
// kNoAddress and an empty callsign remove what is stored.
esp_err_t set_own_address(uint32_t address);
esp_err_t set_own_callsign(const char* callsign);

// A display delays the writes of its own settings with those of the device:
// poll runs each second on the event loop, flush when the device restarts or
// leaves the ON mode. The struct lives as long as the program.
struct DelayedWrites {
	void (*poll)(int64_t now_us);
	void (*flush)();
};
void add_delayed_writes(const DelayedWrites& writes);
// Erases the whole NVS partition and starts over with defaults. Explicit
// console action only.
esp_err_t format_nvs_partition();

// The struct stored under a key of the namespace, for the one who knows its
// layout. Under kNvsKey these are the settings in use: read returns
// them, write replaces them as a change of a screen does.
// ESP_ERR_NOT_FOUND when nothing of that size is stored under the key.
esp_err_t read(const char* key, void* out, size_t size);
esp_err_t write(const char* key, const void* blob, size_t size);
// Removes every key of the namespace. The settings in use are the defaults.
esp_err_t erase_application_settings();
}
