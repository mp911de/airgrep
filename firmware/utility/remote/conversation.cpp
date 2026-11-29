#include "conversation.hpp"

#include <algorithm>

#include "traffic/traffic_table.hpp"

namespace remote {
namespace {
using namespace std::chrono_literals;
using usb::protocol::Service;

constexpr auto kHelloEvery = 1000ms;
// Empty for a device that stores no settings under the key: its firmware is
// built for another display.
std::vector<uint8_t> stored_settings(device::Session& session,
									 const std::string& key) {
	try {
		return session.read_settings(key);
	} catch (const device::Refused& refused) {
		if (refused.status == usb::protocol::Status::unknown_settings) {
			return {};
		}
		throw;
	}
}
}

Conversation::Conversation(device::Transport& transport)
	: session_(transport),
	  hello_(session_.hello()),
	  can_read_(hello_.service == Service::present) {}

Conversation::Step Conversation::step(Time now, Requests requests) {
	for (const auto& [key, bytes] : requests.settings_writes) {
		session_.write_settings(key, bytes);
	}
	if (const std::optional<adsbee::Gnss>& gnss = requests.gnss) {
		session_.send(device::Command::update_gnss, device::bytes_of(*gnss));
	}
	for (const Mute& mute : requests.mutes) {
		session_.set_muted(mute.address, mute.source, mute.muted);
	}
	if (requests.settings_key && !requests.stop) {
		return {.next = now,
				.settings = can_read_ ? stored_settings(session_,
														*requests.settings_key)
									  : std::vector<uint8_t>{}};
	}
	if (requests.restart) {
		if (*requests.restart == Restart::factory_reset) {
			session_.erase_settings();
		}
		session_.send(*requests.restart == Restart::bootloader
						  ? device::Command::enter_bootloader
						  : device::Command::reboot);
		return {};
	}
	if (requests.stop) {
		return {};
	}
	const bool watching = can_read_ && requests.picture_interval.has_value();
	if (!watching) {
		last_picture_start_.reset();
	} else if (!last_picture_start_ ||
			   now >= *last_picture_start_ + *requests.picture_interval) {
		device::DeviceState picture = session_.read_device_state(
			device::kDisplayComponents, traffic::kListed);
		hello_ = picture.hello;
		next_hello_ = now + kHelloEvery;
		last_picture_start_ = now;
		return {.next = std::min(now + *requests.picture_interval, next_hello_),
				.picture = std::move(picture)};
	}
	if (now >= next_hello_) {
		hello_ = session_.hello();
		next_hello_ = now + kHelloEvery;
	}
	return {.next = watching ? std::min(*last_picture_start_ +
											*requests.picture_interval,
										next_hello_)
							 : next_hello_};
}
}
