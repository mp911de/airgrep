#include <cstdio>

#include "console.h"
#include "display/display_panel.hpp"

namespace {
int prepare_firmware_upgrade(int argc, char**) {
	if (argc != 1) {
		std::printf("usage: prepare_firmware_upgrade\n");
		return 1;
	}
	display::hand_over();
	std::printf("Ready for the firmware upgrade.\n");
	return 0;
}
}

esp_err_t console_register_prepare_firmware_upgrade(void) {
	esp_console_cmd_t command{};
	command.command = "prepare_firmware_upgrade";
	command.help =
		"Show the install screen and darken the display before a firmware "
		"upgrade resets the device into its ROM.";
	command.func = prepare_firmware_upgrade;
	return console_register(&command);
}
