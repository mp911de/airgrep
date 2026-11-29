#include "usb_commands.hpp"

#include <cstring>

namespace usb::protocol {
namespace {
Reply status_reply(Status status, std::span<uint8_t> response) {
	return {encode_status(status, response), status};
}

Reply list_traffic(const uint8_t* payload, const Services& services,
				   std::span<uint8_t> response) {
	if (!services.list_traffic || !services.tracked_size_bytes ||
		response.size() < kStatusSize + kListCountsSize) {
		return status_reply(Status::internal_error, response);
	}
	const size_t room = (response.size() - kStatusSize - kListCountsSize) /
						services.tracked_size_bytes;
	const size_t limit = read16(payload) < room ? read16(payload) : room;
	uint8_t* body = response.data() + kStatusSize;
	auto listed =
		services.list_traffic(services.owner, body + kListCountsSize, limit);
	if (!listed || listed->written > limit ||
		listed->written > listed->available) {
		return status_reply(Status::internal_error, response);
	}
	write16(body + kListPresentOffset, listed->available);
	write16(body + kListReturnedOffset, listed->written);
	return Reply{encode_response(
		Command::list_traffic, Status::ok, response,
		kListCountsSize + listed->written * services.tracked_size_bytes)};
}

Reply access_settings(Command command, const uint8_t* payload, size_t size,
					  const Services& services, std::span<uint8_t> response) {
	if (command == Command::write_settings && !size) {
		const bool erased =
			services.erase_settings && services.erase_settings(services.owner);
		return status_reply(erased ? Status::ok : Status::internal_error,
							response);
	}
	const char* key = reinterpret_cast<const char*>(payload);
	const Stored* stored = nullptr;
	if (!payload[kKeySize - 1]) {
		for (const Stored& known : services.settings) {
			if (!std::strcmp(key, known.key)) {
				stored = &known;
			}
		}
	}
	if (!stored) {
		return status_reply(Status::unknown_settings, response);
	}
	if (command == Command::read_settings) {
		if (stored->size > response.size() - kStatusSize) {
			return status_reply(Status::internal_error, response);
		}
		uint8_t* out = response.data() + kStatusSize;
		if (!stored->load(services.owner, key, out, stored->size) ||
			!stored->valid(out)) {
			stored->defaults(out);
		}
		return Reply{encode_response(success_response(command), Status::ok,
									 response, stored->size)};
	}
	const uint8_t* blob = payload + kKeySize;
	if (size - kKeySize != stored->size || !stored->valid(blob)) {
		return status_reply(Status::unknown_settings, response);
	}
	const bool kept = stored->save(services.owner, key, blob, stored->size);
	return status_reply(kept ? Status::ok : Status::internal_error, response);
}

Reply access_state(Command command, const uint8_t* payload, size_t size,
				   const Services& services, std::span<uint8_t> response) {
	const StateAccess access = services.find
								   ? services.find(services.owner, payload[0])
								   : StateAccess{};
	if (!access.read || !access.write || !access.size) {
		return status_reply(Status::unknown_component, response);
	}
	if (command == Command::read) {
		if (access.size > UINT16_MAX - kStatusSize ||
			access.size > response.size() - kStatusSize) {
			return status_reply(Status::internal_error, response);
		}
		if (!access.read(access.owner,
						 {response.data() + kStatusSize, access.size})) {
			return status_reply(Status::internal_error, response);
		}
		return Reply{encode_response(success_response(command), Status::ok,
									 response, access.size)};
	}
	if (size - 5 != access.size) {
		return status_reply(Status::invalid_length, response);
	}
	const size_t offset = read16(payload + 1);
	const size_t length = read16(payload + 3);
	if (offset > access.size || length > access.size - offset) {
		return status_reply(Status::invalid_range, response);
	}
	if (length &&
		!access.write(access.owner, offset, {payload + 5 + offset, length})) {
		return status_reply(Status::internal_error, response);
	}
	return status_reply(Status::ok, response);
}
}

Reply execute_data(Command command, const uint8_t* payload, size_t size,
				   int64_t now_us, const Services& services, uint8_t* output,
				   size_t capacity) {
	const std::span<uint8_t> response{output, capacity};
	if (capacity < kStatusSize) {
		return {0, Status::internal_error};
	}
	switch (command) {
		case Command::read:
		case Command::write:
			return access_state(command, payload, size, services, response);
		case Command::list_traffic:
			return list_traffic(payload, services, response);
		case Command::read_settings:
		case Command::write_settings:
			return access_settings(command, payload, size, services, response);
		case Command::update_traffic: {
			if (!services.target_size || size % services.target_size ||
				size / services.target_size > kTrafficBatchTargets) {
				return status_reply(Status::invalid_length, response);
			}
			const bool applied =
				services.update_traffic &&
				services.update_traffic(services.owner, payload,
										size / services.target_size, now_us);
			return status_reply(applied ? Status::ok : Status::internal_error,
								response);
		}
		case Command::update_gnss: {
			if (!services.gnss_size || size != services.gnss_size) {
				return status_reply(Status::invalid_length, response);
			}
			const bool applied =
				services.update_gnss &&
				services.update_gnss(services.owner, payload, now_us);
			return status_reply(applied ? Status::ok : Status::internal_error,
								response);
		}
		case Command::set_muted: {
			if (size != kMuteSize) {
				return status_reply(Status::invalid_length, response);
			}
			if (payload[5] > 1) {
				return status_reply(Status::invalid_range, response);
			}
			const uint32_t address =
				read16(payload) | (uint32_t{read16(payload + 2)} << 16U);
			const bool applied = services.set_muted &&
								 services.set_muted(services.owner, address,
													payload[4], payload[5]);
			return status_reply(applied ? Status::ok : Status::internal_error,
								response);
		}
		default:
			return status_reply(Status::unknown_command, response);
	}
}
}
