#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "usb_constants.h"

namespace usb::protocol {

inline constexpr uint8_t kVersion = 1;
inline constexpr int64_t kTimeoutUs = 3000000;
inline constexpr size_t kHeaderSize = 6;
inline constexpr size_t kStatusSize = kHeaderSize + 1;
inline constexpr size_t kHelloSize = 503;
inline constexpr size_t kListCountsSize = 4, kListPresentOffset = 0,
						kListReturnedOffset = 2;
// A settings key travels as this many bytes: its characters, its end and
// zeros. It is the key in NVS, which takes 15 characters.
inline constexpr size_t kKeySize = 16;
inline constexpr size_t kTrafficBatchTargets = 32;
// SET_MUTED: the address, 4 bytes, the source and 1 to mute or 0 to end it.
inline constexpr size_t kMuteSize = 6;

constexpr uint16_t read16(const uint8_t* bytes) {
	return static_cast<uint16_t>(bytes[0] | (unsigned{bytes[1]} << 8U));
}

constexpr void write16(uint8_t* bytes, size_t value) {
	bytes[0] = static_cast<uint8_t>(value);
	bytes[1] = static_cast<uint8_t>(value >> 8U);
}

enum class Command : uint8_t {
	hello = 0x01,
	read = 0x02,
	write = 0x03,
	update_traffic = 0x04,
	update_gnss = 0x05,
	reboot = 0x06,
	enter_bootloader = 0x07,
	list_traffic = 0x08,
	read_settings = 0x09,
	write_settings = 0x0a,
	set_muted = 0x0b,
	status = 0x80,
};

constexpr Command success_response(Command command) {
	switch (command) {
		case Command::hello:
		case Command::read:
		case Command::list_traffic:
		case Command::read_settings:
			return command;
		default:
			return Command::status;
	}
}

enum class Status : uint8_t {
	ok,
	crc_mismatch,
	version_mismatch,
	unknown_command,
	unknown_component,
	invalid_length,
	invalid_range,
	internal_error,

	unknown_settings,
};

// Whether READ, WRITE, the UPDATE and the SETTINGS commands exist in this
// firmware.
enum class Service : uint8_t { absent, present };
constexpr size_t service_count = static_cast<size_t>(Service::present) + 1;

struct Hello {
	uint64_t uptime_seconds;
	char firmware_version[32];
	char variant[32];
	uint32_t internal_free, internal_minimum, internal_total;
	uint32_t psram_free, psram_minimum, psram_total;
	uint32_t health;
	uint8_t mode, cpu_core0, cpu_core1, cpu_overall;
	Service service;
	uint8_t reserved[7];
	char firmware_description[128];
	char board[128];
	char chip[128];
};

static_assert(std::endian::native == std::endian::little);
static_assert(sizeof(Hello) == 496);
static_assert(kHelloSize == kStatusSize + sizeof(Hello));
static_assert(offsetof(Hello, uptime_seconds) == 0);
static_assert(offsetof(Hello, firmware_version) == 8);
static_assert(offsetof(Hello, variant) == 40);
static_assert(offsetof(Hello, internal_free) == 72);
static_assert(offsetof(Hello, internal_minimum) == 76);
static_assert(offsetof(Hello, internal_total) == 80);
static_assert(offsetof(Hello, psram_free) == 84);
static_assert(offsetof(Hello, psram_minimum) == 88);
static_assert(offsetof(Hello, psram_total) == 92);
static_assert(offsetof(Hello, health) == 96);
static_assert(offsetof(Hello, mode) == 100);
static_assert(offsetof(Hello, cpu_core0) == 101);
static_assert(offsetof(Hello, cpu_core1) == 102);
static_assert(offsetof(Hello, cpu_overall) == 103);
static_assert(offsetof(Hello, service) == 104);
static_assert(offsetof(Hello, reserved) == 105);
static_assert(offsetof(Hello, firmware_description) == 112);
static_assert(offsetof(Hello, board) == 240);
static_assert(offsetof(Hello, chip) == 368);

uint16_t crc16(const uint8_t* bytes, size_t size, uint16_t seed = 0xffff);

// Integrity checking streams over the frame. The transport owns payload storage
// and only dispatches it after this decoder completes with Status::ok.
class Decoder {
   public:
	explicit Decoder(bool service_commands = false) noexcept
		: service_commands_(service_commands) {}
	bool feed(uint8_t byte, int64_t now_us);
	bool timed_out(int64_t now_us) const;
	void reset();
	Command command() const { return static_cast<Command>(header_[3]); }
	Status status() const { return status_; }
	uint16_t frame_length() const { return length_; }

   private:
	uint8_t header_[kHeaderSize]{};
	uint32_t received_ = 0;
	uint16_t length_ = 0, crc_ = 0xffff;
	int64_t started_us_ = 0;
	Status status_ = Status::internal_error;
	bool complete_ = false;
	bool service_commands_;
};

size_t encode_status(Status status, std::span<uint8_t> output);
size_t encode_hello(const Hello& hello, std::span<uint8_t> output);

size_t encode_response(Command command, Status status,
					   std::span<uint8_t> output, size_t payload_size);

struct Reply {
	size_t size;
	Status status = Status::ok;
	Command after_send = Command::status;
};

// A completed frame either has an immediate reply or needs a data service.
// A reset takes effect after its acknowledgement reaches the host.
inline std::optional<Reply> route(const Decoder& request,
								  std::span<uint8_t> output, auto&& hello) {
	if (request.status() != Status::ok) {
		return Reply{encode_status(request.status(), output), request.status()};
	}
	switch (request.command()) {
		case Command::hello:
			return Reply{encode_hello(hello(), output)};
		case Command::reboot:
		case Command::enter_bootloader:
			return Reply{encode_status(Status::ok, output), Status::ok,
						 request.command()};
		default:
			return std::nullopt;
	}
}

}
