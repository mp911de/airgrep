#pragma once

#include <chrono>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "device/device_state.hpp"

namespace remote {
// The requests to one device in their order: HELLO once a second to notice
// that the device is gone, and a picture as often as a display wants one. It
// has no thread and reads no clock: its caller says what time it is.
class Conversation {
   public:
	using Time = std::chrono::steady_clock::time_point;
	enum class Restart { reboot, bootloader, factory_reset };
	struct Mute {
		uint32_t address;
		traffic::Source source;
		bool muted;
	};
	struct Requests {
		std::optional<std::chrono::milliseconds> picture_interval;
		std::optional<Restart> restart;
		std::optional<std::string> settings_key;
		// The bytes to write under each key.
		std::map<std::string, std::vector<uint8_t>> settings_writes;
		std::optional<adsbee::Gnss> gnss;
		// In the order they were asked.
		std::vector<Mute> mutes;
		// Ends the conversation once the settings are written and the restart
		// is sent.
		bool stop = false;
	};
	struct Step {
		// When the next step is due without anything new asked. Nothing once
		// the conversation ended.
		std::optional<Time> next;
		std::optional<device::DeviceState> picture;
		// What the device stores under the key asked for. Empty when it
		// stores nothing under it.
		std::optional<std::vector<uint8_t>> settings;
	};

	explicit Conversation(device::Transport& transport);
	const device::Hello& hello() const { return hello_; }
	bool supports_component_reads() const { return can_read_; }
	// Sends what is due at this time. A failure of the device is an Error.
	Step step(Time now, Requests requests);

   private:
	device::Session session_;
	device::Hello hello_;
	bool can_read_;
	Time next_hello_{};
	std::optional<Time> last_picture_start_;
};
}
