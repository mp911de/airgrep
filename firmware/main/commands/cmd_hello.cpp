#include <cstdio>

#include "console.h"
#include "esp_app_desc.h"
#include "esp_partition.h"
#include "system/device_info.h"
#include "tz/tz.hpp"

namespace {
int hello(int, char**) {
	const auto* app = esp_partition_find_first(
		ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, "factory");
	const auto* tz = esp_partition_find_first(
		ESP_PARTITION_TYPE_DATA,
		static_cast<esp_partition_subtype_t>(tz::kPartitionSubtype),
		tz::kPartitionLabel);
	if (!app || !tz || app->encrypted || tz->encrypted) {
		return 1;
	}
	std::printf("\nAIRGREP/1\t%s\t%s\t%s\t%s\t%lu\t%lu\t%lu\t%lu\n",
				device_board_name(), device_serial(),
				esp_app_get_description()->version, device_variant(),
				(unsigned long)app->address, (unsigned long)app->size,
				(unsigned long)tz->address, (unsigned long)tz->size);
	return 0;
}
}

esp_err_t console_register_hello(void) {
	esp_console_cmd_t command{};
	command.command = "hello";
	command.help = "Identify firmware and upgrade partitions.";
	command.func = hello;
	return console_register(&command);
}
