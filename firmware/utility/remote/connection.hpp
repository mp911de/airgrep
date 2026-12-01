#pragma once

#include <condition_variable>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>

#include "connection_phase.h"
#include "conversation.hpp"

namespace remote {
class Connection {
   public:
	struct Status {
		airgrep_phase phase = AIRGREP_CONNECTING;
		std::string error;
		device::Hello hello{};
		bool supports_component_reads = false;
		std::chrono::microseconds last_picture_read_time{0};
		uint64_t pictures = 0;
	};

	using Open = std::function<std::unique_ptr<device::Transport>()>;
	explicit Connection(Open open);
	~Connection();
	Connection(const Connection&) = delete;
	Connection& operator=(const Connection&) = delete;
	Connection(Connection&&) = delete;
	Connection& operator=(Connection&&) = delete;

	Status status() const;
	// Unlike its address, never that of another Connection.
	uint64_t id() const { return id_; }
	void watch(std::chrono::milliseconds interval);
	bool take_new_picture(device::DeviceState& picture);
	bool copy_latest_picture(device::DeviceState& picture) const;
	void reboot();
	void enter_bootloader();
	bool entering_bootloader() const;
	void reset_settings();

	void read_settings(std::string key);
	std::optional<std::vector<uint8_t>> settings_read();
	void write_settings(std::string key, std::vector<uint8_t> settings);
	void update_gnss(const adsbee::Gnss& gnss);
	void set_muted(uint32_t address, traffic::Source source, bool muted);
	void set_day(std::chrono::sys_days day);
	std::chrono::sys_days day() const;

   private:
	template <typename Change>
	void update_and_wake(Change change);
	void run(const Open& open);
	void converse(Conversation& conversation);
	void wait(Conversation::Time until,
			  std::chrono::milliseconds interval_at_snapshot);

	mutable std::mutex mutex_;
	std::condition_variable wake_;
	Status status_;
	std::chrono::milliseconds interval_{0};
	using Restart = Conversation::Restart;
	std::optional<Restart> restart_;
	std::optional<std::string> pending_settings_key_;
	std::optional<std::vector<uint8_t>> settings_read_;
	std::map<std::string, std::vector<uint8_t>> pending_settings_writes_;
	std::optional<adsbee::Gnss> pending_gnss_;
	std::vector<Conversation::Mute> pending_mutes_;
	std::optional<std::chrono::sys_days> day_;
	std::optional<device::DeviceState> picture_;
	bool taken_ = false;
	bool stopping_ = false;
	const uint64_t id_ = next_id();
	static uint64_t next_id();
	std::thread thread_;
};
}
