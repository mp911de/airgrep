#pragma once

#include "esp_err.h"
#include "settings_model.hpp"

namespace settings {
inline constexpr char kNvsNamespace[] = "airgrep";

struct Status {
	bool loaded = false;
	uint16_t stored_version = 0;
	esp_err_t last_error = ESP_OK;
};

esp_err_t init();
Settings copy();
Status status();
esp_err_t set(const char* name, const char* value);
esp_err_t reset();

esp_err_t set_altitude_filter(uint16_t feet);
esp_err_t set_tz_detect(bool on);
esp_err_t set_zone(const char* zone);
esp_err_t set_own_address(uint32_t address);
esp_err_t set_own_callsign(const char* callsign);

struct DelayedWrites {
	void (*poll)(int64_t now_us);
	void (*flush)();
};
void add_delayed_writes(const DelayedWrites& writes);
esp_err_t format_nvs_partition();

esp_err_t read(const char* key, void* out, size_t size);
esp_err_t write(const char* key, const void* blob, size_t size);
esp_err_t erase_application_settings();
}
