#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <optional>

#include "display/settings.hpp"
#include "display/settings_adapter.hpp"

#define CASE_TAG "[settings]"
#include "case.h"

namespace {
using display::UiSettings;
constexpr char kKey[] = "display";

uint8_t kept[sizeof(UiSettings)];
size_t kept_size;
bool flash_works;
size_t reads, writes;

EspErrorCode read_flash(const char* key, void* out, size_t size) {
	reads++;
	if (std::strcmp(key, kKey) || size != kept_size) {
		return -1;
	}
	std::memcpy(out, kept, size);
	return 0;
}

EspErrorCode write_flash(const char* key, const void* blob, size_t size) {
	writes++;
	if (!flash_works || std::strcmp(key, kKey) || size > sizeof kept) {
		return -1;
	}
	std::memcpy(kept, blob, size);
	kept_size = size;
	return 0;
}

UiSettings in_flash() {
	TEST_ASSERT_EQUAL_UINT(sizeof(UiSettings), kept_size);
	UiSettings settings;
	std::memcpy(&settings, kept, sizeof settings);
	return settings;
}

display::SettingsStore fresh() {
	kept_size = 0;
	flash_works = true;
	reads = writes = 0;
	return {kKey, {read_flash, write_flash}};
}

}

CASE(loaded, "Display settings load what is stored, or the defaults") {
	display::SettingsStore store = fresh();
	store.load();
	TEST_ASSERT_EQUAL_UINT8(4, store.settings().radar_range_nm);
	TEST_ASSERT_FALSE(store.settings().conflict_indicator);
	TEST_ASSERT_EQUAL_UINT(0, kept_size);

	UiSettings before;
	before.radar_range_nm = 16;
	before.conflict_indicator = true;
	std::memcpy(kept, &before, sizeof before);
	kept_size = sizeof before;
	store.load();
	TEST_ASSERT_EQUAL_UINT8(16, store.settings().radar_range_nm);
	TEST_ASSERT_TRUE(store.settings().conflict_indicator);

	before.version++;
	std::memcpy(kept, &before, sizeof before);
	store.load();
	TEST_ASSERT_EQUAL_UINT8(4, store.settings().radar_range_nm);
	TEST_ASSERT_FALSE(store.settings().conflict_indicator);

	before.version = display::kSettingsVersion;
	std::memcpy(kept, &before, sizeof before);
	kept[offsetof(UiSettings, conflict_indicator)] = 2;
	store.load();
	TEST_ASSERT_EQUAL_UINT8(4, store.settings().radar_range_nm);
	TEST_ASSERT_FALSE(store.settings().conflict_indicator);
}

CASE(set, "A change is in use and stored, and read from RAM from then on") {
	display::SettingsStore store = fresh();
	store.load();
	const size_t loaded = reads;
	UiSettings next;
	next.conflict_indicator = true;
	next.radar_range_nm = 32;
	TEST_ASSERT_TRUE(store.store_now(next));
	TEST_ASSERT_TRUE(store.settings().conflict_indicator);
	TEST_ASSERT_EQUAL_UINT8(32, store.settings().radar_range_nm);
	TEST_ASSERT_TRUE(in_flash().conflict_indicator);
	TEST_ASSERT_EQUAL_UINT8(32, in_flash().radar_range_nm);
	TEST_ASSERT_EQUAL_UINT(loaded, reads);

	kept_size = 0;
	TEST_ASSERT_EQUAL_UINT8(32, store.settings().radar_range_nm);
	store.load();
	TEST_ASSERT_EQUAL_UINT8(4, store.settings().radar_range_nm);
}

CASE(refused, "A change that is not valid or not stored changes nothing") {
	display::SettingsStore store = fresh();
	store.load();
	UiSettings next;
	next.radar_range_nm = 8;
	TEST_ASSERT_TRUE(store.store_now(next));

	UiSettings odd = next;
	odd.radar_range_nm = 5;
	TEST_ASSERT_FALSE(store.store_now(odd));
	UiSettings newer = next;
	newer.version++;
	TEST_ASSERT_FALSE(store.store_now(newer));
	TEST_ASSERT_EQUAL_UINT8(8, store.settings().radar_range_nm);
	TEST_ASSERT_EQUAL_UINT8(8, in_flash().radar_range_nm);

	flash_works = false;
	next.radar_range_nm = 16;
	TEST_ASSERT_FALSE(store.store_now(next));
	TEST_ASSERT_EQUAL_UINT8(8, store.settings().radar_range_nm);
	TEST_ASSERT_EQUAL_UINT8(8, in_flash().radar_range_nm);
}

CASE(debounced,
	 "Changes are in use at once and stored once the settings "
	 "were quiet for the delay") {
	constexpr int64_t delay = settings::kWriteDelayUs;
	display::SettingsStore store = fresh();
	store.load();
	UiSettings next;
	next.radar_range_nm = 8;
	TEST_ASSERT_TRUE(store.use_and_store_later(next, 1000));
	TEST_ASSERT_EQUAL_UINT8(8, store.settings().radar_range_nm);
	next.radar_range_nm = 16;
	TEST_ASSERT_TRUE(store.use_and_store_later(next, 1000 + delay - 1));
	store.poll(1000 + delay);
	store.poll(1000 + 2 * delay - 2);
	TEST_ASSERT_EQUAL_UINT(0, writes);
	TEST_ASSERT_EQUAL_UINT(0, kept_size);
	TEST_ASSERT_EQUAL_UINT8(16, store.settings().radar_range_nm);

	store.poll(1000 + 2 * delay - 1);
	TEST_ASSERT_EQUAL_UINT(1, writes);
	TEST_ASSERT_EQUAL_UINT8(16, in_flash().radar_range_nm);
	store.poll(1000 + 4 * delay);
	TEST_ASSERT_TRUE(store.flush());
	TEST_ASSERT_EQUAL_UINT(1, writes);
}

CASE(flushed,
	 "Powering off stores a pending change at once, a save or a "
	 "load takes its place") {
	constexpr int64_t delay = settings::kWriteDelayUs;
	display::SettingsStore store = fresh();
	store.load();
	UiSettings next;
	next.radar_range_nm = 8;
	TEST_ASSERT_TRUE(store.use_and_store_later(next, 0));
	TEST_ASSERT_TRUE(store.flush());
	TEST_ASSERT_EQUAL_UINT(1, writes);
	TEST_ASSERT_EQUAL_UINT8(8, in_flash().radar_range_nm);
	store.poll(delay);
	TEST_ASSERT_EQUAL_UINT(1, writes);

	next.radar_range_nm = 16;
	TEST_ASSERT_TRUE(store.use_and_store_later(next, delay));
	next.radar_range_nm = 32;
	TEST_ASSERT_TRUE(store.store_now(next));
	store.poll(3 * delay);
	TEST_ASSERT_EQUAL_UINT(2, writes);
	TEST_ASSERT_EQUAL_UINT8(32, store.settings().radar_range_nm);
	TEST_ASSERT_EQUAL_UINT8(32, in_flash().radar_range_nm);

	next.radar_range_nm = 2;
	TEST_ASSERT_TRUE(store.use_and_store_later(next, 3 * delay));
	kept_size = 0;
	store.load();
	store.poll(5 * delay);
	TEST_ASSERT_TRUE(store.flush());
	TEST_ASSERT_EQUAL_UINT(2, writes);
	TEST_ASSERT_EQUAL_UINT(0, kept_size);
	TEST_ASSERT_EQUAL_UINT8(4, store.settings().radar_range_nm);
}

CASE(retried,
	 "A change that cannot be stored stays in use and is tried again "
	 "a delay later") {
	constexpr int64_t delay = settings::kWriteDelayUs;
	display::SettingsStore store = fresh();
	store.load();
	UiSettings next;
	next.radar_range_nm = 8;
	flash_works = false;
	TEST_ASSERT_TRUE(store.use_and_store_later(next, 0));
	store.poll(delay);
	TEST_ASSERT_EQUAL_UINT(1, writes);
	TEST_ASSERT_EQUAL_UINT(0, kept_size);
	TEST_ASSERT_EQUAL_UINT8(8, store.settings().radar_range_nm);
	TEST_ASSERT_FALSE(store.flush());
	TEST_ASSERT_EQUAL_UINT8(8, store.settings().radar_range_nm);

	flash_works = true;
	store.poll(2 * delay - 1);
	TEST_ASSERT_EQUAL_UINT(2, writes);
	store.poll(2 * delay);
	TEST_ASSERT_EQUAL_UINT(3, writes);
	TEST_ASSERT_EQUAL_UINT8(8, in_flash().radar_range_nm);

	UiSettings odd = next;
	odd.radar_range_nm = 5;
	TEST_ASSERT_FALSE(store.use_and_store_later(odd, 2 * delay));
	TEST_ASSERT_EQUAL_UINT8(8, store.settings().radar_range_nm);
	store.poll(4 * delay);
	TEST_ASSERT_EQUAL_UINT(3, writes);
}

CASE(brightness, "Brightness steps run from 1 to the last") {
	UiSettings settings;
	TEST_ASSERT_TRUE(is_valid(settings));
	settings.brightness_mode = display::BrightnessMode::manual;
	settings.brightness_step = settings.brightness_automatic_step = 1;
	TEST_ASSERT_TRUE(is_valid(settings));

	for (uint8_t UiSettings::* const step :
		 {&UiSettings::brightness_step,
		  &UiSettings::brightness_automatic_step}) {
		for (const uint8_t outside :
			 {uint8_t{0}, uint8_t(display::kBrightnessSteps + 1)}) {
			UiSettings odd;
			odd.*step = outside;
			TEST_ASSERT_FALSE(is_valid(odd));
		}
	}
	UiSettings odd;
	odd.brightness_mode = display::BrightnessMode{2};
	TEST_ASSERT_FALSE(is_valid(odd));
}

CASE(pressure_unit,
	 "The pressure unit is hPa or inHg, and the reserved 0 of before reads as "
	 "hPa") {
	UiSettings settings;
	settings.pressure_unit = display::PressureUnit::inhg;
	TEST_ASSERT_TRUE(is_valid(settings));
	settings.pressure_unit = display::PressureUnit{2};
	TEST_ASSERT_FALSE(is_valid(settings));

	uint8_t stored[sizeof(UiSettings)];
	std::memcpy(stored, &settings, sizeof stored);
	stored[offsetof(UiSettings, pressure_unit)] = 0;
	const std::optional<UiSettings> read = UiSettings::decode(stored);
	TEST_ASSERT_TRUE(read.has_value());
	TEST_ASSERT_TRUE(read->pressure_unit == display::PressureUnit::hpa);
}

#ifndef ESP_PLATFORM
int main() {
	UNITY_BEGIN();
	RUN_TEST(loaded);
	RUN_TEST(set);
	RUN_TEST(refused);
	RUN_TEST(debounced);
	RUN_TEST(flushed);
	RUN_TEST(retried);
	RUN_TEST(brightness);
	RUN_TEST(pressure_unit);
	return UNITY_END();
}
#endif
