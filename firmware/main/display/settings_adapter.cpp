#include "settings_adapter.hpp"

#include <mutex>

#include "esp_timer.h"
#include "events/events.hpp"
#include "loop.hpp"
#include "settings/application_settings.hpp"
#include "settings/settings.hpp"
#include "variant.hpp"

namespace display {
namespace {
std::mutex mutex;

SettingsStore store{kSettingsKey, {settings::read, settings::write}};

constexpr settings::DelayedWrites kDelayedWrites{
	[](int64_t now_us) {
		const std::scoped_lock guard(mutex);
		store.poll(now_us);
	},
	[] {
		const std::scoped_lock guard(mutex);
		store.flush();
	}};

void publish_change() {
	loop::submit({"display settings changed", [](loop::Handle, loop::Value&) {
					  events::publish(
						  events::Event::display_settings_changed());
					  return loop::Result::done;
				  }});
}

void change(auto edit) {
	{
		const std::scoped_lock guard(mutex);
		UiSettings settings = store.settings();
		edit(settings);
		if (!store.use_and_store_later(settings, esp_timer_get_time())) {
			return;
		}
	}
	publish_change();
}
}

EspErrorCode start_settings() {
	{
		const std::scoped_lock guard(mutex);
		store.load();
	}
	settings::add_delayed_writes(kDelayedWrites);
	return ESP_OK;
}

UiSettings settings_in_use() {
	const std::scoped_lock guard(mutex);
	return store.settings();
}

bool store_settings(const UiSettings& settings) {
	{
		const std::scoped_lock guard(mutex);
		if (!store.store_now(settings)) {
			return false;
		}
	}
	publish_change();
	return true;
}

void set_theme(Theme theme) {
	change([theme](UiSettings& settings) { settings.theme = theme; });
}

void set_track_history(bool on) {
	change([on](UiSettings& settings) { settings.track_history = on; });
}

void set_symbol_style(SymbolStyle style) {
	change([style](UiSettings& settings) { settings.symbol_style = style; });
}

void set_conflict_indicator(bool on) {
	change([on](UiSettings& settings) { settings.conflict_indicator = on; });
}

void set_radar_range(uint8_t range_nm) {
	change([range_nm](UiSettings& settings) {
		settings.radar_range_nm = range_nm;
	});
}

void set_brightness_mode(BrightnessMode mode) {
	change([mode](UiSettings& settings) { settings.brightness_mode = mode; });
}

void set_brightness_step(uint8_t step, bool light_sensor) {
	change([step, light_sensor](UiSettings& settings) {
		settings.brightness_step_in_use(light_sensor) = step;
	});
}

void set_pressure_unit(PressureUnit unit) {
	change([unit](UiSettings& settings) { settings.pressure_unit = unit; });
}
}

namespace application_settings {
esp_err_t erase_application_settings() {
	const std::scoped_lock guard(display::mutex);
	const esp_err_t result = settings::erase_application_settings();
	if (result == ESP_OK) {
		display::store.load();
		display::publish_change();
	}
	return result;
}

esp_err_t format_nvs_partition() {
	const std::scoped_lock guard(display::mutex);
	const esp_err_t result = settings::format_nvs_partition();
	if (result == ESP_OK) {
		display::store.load();
		display::publish_change();
	}
	return result;
}
}
