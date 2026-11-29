#pragma once

#include <atomic>
#include <memory>
#include <string_view>

#include "emulator.hpp"

// Devices in a known state, one per scene of docs/ui-design/sketch.
namespace device::fixtures {
// The USB serial of every fixture, its factory MAC.
inline constexpr char kSerial[] = "a1b2c3d4e5f6";
// A fixture as a device to talk to. The name is that of the fixture, and
// after it the stored display settings that differ from the sketch: dark,
// tracks, simple-symbols, conflict-indicator, range=NM, language=CODE.
// zone=NAME is the stored time zone of the device, chosen by hand, and
// no-own-ship a device that stores neither address nor callsign,
// altitude-filter=FEET the altitude filter it stores. no-utc is a GNSS that
// does not know UTC yet.
// brightness=STEP is the stored level by hand, auto-brightness=STEP automatic
// and where it is moved to. backlight and light-sensor are words for panel_of.
// Error for a word it does not know.
// The device runs as long past its scene as since_scene_ms says, in whole
// seconds: the own ship and every Target hold their course. Whoever drives the
// device sets it, no clock does. Without it the device stays at its scene.
// flash is where the device stores its settings. One that holds settings is
// that of this device before it restarted: the device starts from them and
// the words of the name store nothing.
std::unique_ptr<Transport> open(
	std::string_view name,
	std::shared_ptr<const std::atomic<int64_t>> since_scene_ms = nullptr,
	std::shared_ptr<EmulatorFlash> flash = nullptr);
// The panel the display of a fixture runs on: backlight in its name is one
// that can be dimmed, light-sensor one that also measures the light around it.
struct Panel {
	bool dimmable = false, light_sensor = false;
};
Panel panel_of(std::string_view name);
// The GNSS data of the fixture of this name, to hand to another device. Error
// for a name it does not know.
adsbee::Gnss gnss_of(std::string_view name);
}
