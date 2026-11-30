#include <cstdio>
#include <string_view>
#include <vector>

#include "system/health.hpp"
#include "usb/usb_protocol.hpp"

// Writes to stdout the HELLO frame of the firmware's encoder for the values
// that tests/host/test_usb_layout.py expects.
int main(int argc, char** argv) {
	using namespace usb::protocol;
	if (argc == 2 && std::string_view(argv[1]) == "--health") {
		for (uint32_t bit = 1; bit <= health::kConflictEngine; bit <<= 1) {
			char text[256];
			health::format(bit, text, sizeof text);
			std::puts(text);
		}
		return 0;
	}
	const Hello hello{.uptime_seconds = 0x0807060504030201ULL,
					  .firmware_version = "0.1.0",
					  .variant = "Variant",
					  .internal_free = 1300,
					  .internal_minimum = 1100,
					  .internal_total = 1500,
					  .psram_free = 2300,
					  .psram_minimum = 2100,
					  .psram_total = 2500,
					  .health = health::kAdsbee | health::kAdsbeeTimeout |
								health::kGnssBackupBattery | health::kMemory |
								health::kConflictEngine,
					  .mode = 1,
					  .cpu_core0 = 17,
					  .cpu_core1 = 63,
					  .cpu_overall = 40,
					  .service = Service::present,
					  .firmware_description = "Firmware",
					  .board = "Board",
					  .chip = "Chip"};
	std::vector<uint8_t> frame(kHelloSize);
	const size_t size = encode_hello(hello, frame);
	const bool written = std::fwrite(frame.data(), 1, size, stdout) == size;
	return size == kHelloSize && written ? 0 : 1;
}
