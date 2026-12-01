#pragma once

#include <chrono>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "device/device_state.hpp"

namespace remote {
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
		std::map<std::string, std::vector<uint8_t>> settings_writes;
		std::optional<adsbee::Gnss> gnss;
		std::vector<Mute> mutes;
		bool stop = false;
	};
	struct Step {
		std::optional<Time> next;
		std::optional<device::DeviceState> picture;
		std::optional<std::vector<uint8_t>> settings;
	};

	explicit Conversation(device::Transport& transport);
	const device::Hello& hello() const { return hello_; }
	bool supports_component_reads() const { return can_read_; }
	Step step(Time now, Requests requests);

   private:
	device::Session session_;
	device::Hello hello_;
	bool can_read_;
	Time next_hello_{};
	std::optional<Time> last_picture_start_;
};
}
