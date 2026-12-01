#pragma once

#include <atomic>
#include <memory>
#include <string_view>

#include "emulator.hpp"

namespace device::fixtures {
inline constexpr char kSerial[] = "a1b2c3d4e5f6";
std::unique_ptr<Transport> open(
	std::string_view name,
	std::shared_ptr<const std::atomic<int64_t>> since_scene_ms = nullptr,
	std::shared_ptr<EmulatorFlash> flash = nullptr);
struct Panel {
	bool dimmable = false, light_sensor = false;
};
Panel panel_of(std::string_view name);
adsbee::Gnss gnss_of(std::string_view name);
}
