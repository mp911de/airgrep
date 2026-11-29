#include "settings.hpp"

#include <atomic>
#include <cstring>
#include <mutex>

#include "esp_system.h"
#include "esp_timer.h"
#include "events/events.hpp"
#include "freertos/FreeRTOS.h"
#include "loop.hpp"
#include "nvs.h"
#include "nvs_flash.h"
#include "pending_write.hpp"
#include "tz/tz.hpp"

namespace settings {
namespace {
portMUX_TYPE mutex = portMUX_INITIALIZER_UNLOCKED;
Settings current;
Status state;
std::mutex nvs_mutex;
bool nvs_ready;
// nvs_mutex guards it.
PendingWrite pending_write;
std::atomic<const DelayedWrites*> display_writes;
constexpr uint32_t kPollMs = 1000;

void publish(const Settings& settings, const Status& status) {
	portENTER_CRITICAL(&mutex);
	current = settings;
	state = status;
	portEXIT_CRITICAL(&mutex);
}

static_assert(sizeof kNvsKey <= NVS_KEY_NAME_MAX_SIZE);

esp_err_t update_namespace(auto change) {
	if (!nvs_ready) {
		return ESP_ERR_INVALID_STATE;
	}
	nvs_handle_t handle = 0;
	esp_err_t result = nvs_open(kNvsNamespace, NVS_READWRITE, &handle);
	if (result != ESP_OK) {
		return result;
	}
	result = change(handle);
	if (result == ESP_OK) {
		result = nvs_commit(handle);
	}
	nvs_close(handle);
	return result;
}

esp_err_t save(const char* key, const void* blob, size_t size) {
	return update_namespace([&](nvs_handle_t handle) {
		return nvs_set_blob(handle, key, blob, size);
	});
}

esp_err_t save(const Settings& settings) {
	return save(kNvsKey, &settings, sizeof settings);
}

// False when NVS holds no blob that decodes.
bool load(Settings& settings) {
	nvs_handle_t handle = 0;
	if (nvs_open(kNvsNamespace, NVS_READONLY, &handle) != ESP_OK) {
		return false;
	}
	Settings stored{};
	size_t size = sizeof stored;
	const esp_err_t result = nvs_get_blob(handle, kNvsKey, &stored, &size);
	nvs_close(handle);
	return result == ESP_OK && decode(&stored, size, settings);
}

esp_err_t commit(const Settings& settings) {
	const esp_err_t result = save(settings);
	Status status = settings::status();
	status.last_error = result;
	if (result == ESP_OK) {
		status.loaded = true;
		status.stored_version = settings.version;
		publish(settings, status);
		tz::apply();
		pending_write.cancel();
	} else {
		publish(settings::copy(), status);
	}
	return result;
}

esp_err_t load_settings() {
	Settings settings = defaults();
	Status status;
	esp_err_t result = nvs_flash_init();
	nvs_ready = result == ESP_OK;
	if (nvs_ready) {
		status.loaded = load(settings);
		if (!status.loaded) {
			result = save(settings);
		}
	}
	status.last_error = result;
	if (result == ESP_OK) {
		status.stored_version = settings.version;
	}
	publish(settings, status);
	tz::apply();
	pending_write.cancel();
	return result;
}

void use_and_write_later(const Settings& settings) {
	publish(settings, status());
	tz::apply();
	pending_write.write_later(esp_timer_get_time());
}

esp_err_t change(auto edit) {
	const std::scoped_lock lock(nvs_mutex);
	Settings settings = copy();
	if (!edit(settings) || !valid(settings)) {
		return ESP_ERR_INVALID_ARG;
	}
	use_and_write_later(settings);
	return ESP_OK;
}

bool write_settings_in_use() { return commit(copy()) == ESP_OK; }

void poll() {
	const int64_t now_us = esp_timer_get_time();
	{
		const std::scoped_lock lock(nvs_mutex);
		pending_write.poll(now_us, write_settings_in_use);
	}
	if (const DelayedWrites* writes = display_writes) {
		writes->poll(now_us);
	}
}

void flush() {
	{
		const std::scoped_lock lock(nvs_mutex);
		pending_write.flush(write_settings_in_use);
	}
	if (const DelayedWrites* writes = display_writes) {
		writes->flush();
	}
}

}

esp_err_t init() {
	const bool flushing =
		loop::schedule_periodic(kPollMs, {"settings",
										  [](loop::Handle, loop::Value&) {
											  poll();
											  return loop::Result::done;
										  }})
			.valid() &&
		events::subscribe(events::mask_for(events::Type::mode_changed),
						  [](const events::Event& event, void*) {
							  if (event.data.mode.to != POWER_MODE_ON) {
								  flush();
							  }
						  });
	// esp_restart runs it, a panic does not.
	const esp_err_t registered =
		flushing ? esp_register_shutdown_handler(flush) : ESP_ERR_NO_MEM;
	const std::scoped_lock lock(nvs_mutex);
	const esp_err_t loaded = load_settings();
	return loaded == ESP_OK ? registered : loaded;
}

void add_delayed_writes(const DelayedWrites& writes) {
	display_writes = &writes;
}

Settings copy() {
	portENTER_CRITICAL(&mutex);
	Settings result = current;
	portEXIT_CRITICAL(&mutex);
	return result;
}

Status status() {
	portENTER_CRITICAL(&mutex);
	Status result = state;
	portEXIT_CRITICAL(&mutex);
	return result;
}

esp_err_t set(const char* name, const char* value) {
	const std::scoped_lock lock(nvs_mutex);
	Settings settings = copy();
	Settings assigned = settings;
	if (!assign(assigned, name, value)) {
		return ESP_ERR_INVALID_ARG;
	}
	if (assigned.tz_detect == settings.tz_detect) {
		settings = assigned;
	} else {
		set_tz_detect(settings, assigned.tz_detect,
					  tz::State::copy().detected_iana_zone);
	}
	return commit(settings);
}

esp_err_t set_altitude_filter(uint16_t feet) {
	return change([feet](Settings& settings) {
		settings.altitude_filter_ft = feet;
		return true;
	});
}

esp_err_t set_tz_detect(bool on) {
	return change([on](Settings& settings) {
		set_tz_detect(settings, on, tz::State::copy().detected_iana_zone);
		return true;
	});
}

esp_err_t set_zone(const char* zone) {
	return change(
		[zone](Settings& settings) { return set_zone(settings, zone); });
}

esp_err_t set_own_address(uint32_t address) {
	return change([address](Settings& settings) {
		settings.own_address = address;
		return true;
	});
}

esp_err_t set_own_callsign(const char* callsign) {
	return change([callsign](Settings& settings) {
		return assign(settings, "own_callsign", callsign);
	});
}

esp_err_t reset() {
	const std::scoped_lock lock(nvs_mutex);
	return commit(defaults());
}

esp_err_t read(const char* key, void* out, size_t size) {
	if (!std::strcmp(key, kNvsKey)) {
		if (size != sizeof(Settings)) {
			return ESP_ERR_NOT_FOUND;
		}
		Settings settings = copy();
		std::memcpy(out, &settings, size);
		return ESP_OK;
	}
	const std::scoped_lock lock(nvs_mutex);
	nvs_handle_t handle = 0;
	if (nvs_open(kNvsNamespace, NVS_READONLY, &handle) != ESP_OK) {
		return ESP_ERR_NOT_FOUND;
	}
	size_t stored = size;
	const esp_err_t result = nvs_get_blob(handle, key, out, &stored);
	nvs_close(handle);
	return result == ESP_OK && stored == size ? ESP_OK : ESP_ERR_NOT_FOUND;
}

esp_err_t write(const char* key, const void* blob, size_t size) {
	const std::scoped_lock lock(nvs_mutex);
	if (std::strcmp(key, kNvsKey)) {
		return save(key, blob, size);
	}
	Settings settings{};
	if (!decode(blob, size, settings)) {
		return ESP_ERR_INVALID_ARG;
	}
	use_and_write_later(settings);
	return ESP_OK;
}

esp_err_t erase_application_settings() {
	const std::scoped_lock lock(nvs_mutex);
	const esp_err_t result = update_namespace(nvs_erase_all);
	if (result == ESP_OK) {
		publish(defaults(), Status{});
		tz::apply();
		pending_write.cancel();
	}
	return result;
}

esp_err_t format_nvs_partition() {
	const std::scoped_lock lock(nvs_mutex);
	esp_err_t result = nvs_flash_deinit();
	if (result == ESP_OK || result == ESP_ERR_NVS_NOT_INITIALIZED) {
		result = nvs_flash_erase();
	}
	if (result != ESP_OK) {
		return result;
	}
	return load_settings();
}
}
