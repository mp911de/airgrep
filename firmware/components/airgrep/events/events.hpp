#pragma once

#include <cstddef>
#include <cstdint>

#include "adsbee/adsbee_protocol.hpp"
#include "subscribers.hpp"
#include "system/power_mode.h"

// Events: facts a component publishes when its state changes, delivered to
// every subscriber of that type. Publish on the loop. Handlers run at once,
// in subscription order, and get nothing that was published before they
// subscribed. Nothing here touches the heap, the loop or the platform.
namespace events {
enum class Type : uint8_t {
	mode_changed,
	wifi_switch_changed,
	mute_switch_changed,
	health_changed,
	battery_low,
	battery_normal,
	barometer_reading,
	fix_lost,
	clock_set,
	charging_started,
	charging_stopped,
	adsbee_initialized,
	adsbee_reply_window_closed,
	gnss_position,
	traffic_changed,
	display_settings_changed,
};

struct Mode {
	power_mode_t from, to;
};

struct Position {
	bool on;
};

struct Health {
	uint32_t previous_mask, current_mask;
};

struct Battery {
	float soc_percent;
};

struct Barometer {
	float pressure_hpa, temperature_c, altitude_m;
};

struct Fix {
	adsbee::AntennaStatus antenna;
};

struct Charging {
	uint8_t phase;  // BQ25798 CHG_STAT
};

class Event {
   private:
	union Data {
		Mode mode;
		Position position;
		Health health;
		Battery battery;
		Barometer barometer;
		Fix fix;
		adsbee::GnssPosition gnss_position;
		Charging charging;
	};
	Event(Type tag, Data payload) : type(tag), data(payload) {}

   public:
	const Type type;
	const Data data;

	static Event mode_changed(Mode value) {
		return {Type::mode_changed, {.mode = value}};
	}
	static Event wifi_switch_changed(Position value) {
		return {Type::wifi_switch_changed, {.position = value}};
	}
	static Event mute_switch_changed(Position value) {
		return {Type::mute_switch_changed, {.position = value}};
	}
	static Event health_changed(Health value) {
		return {Type::health_changed, {.health = value}};
	}
	static Event battery_changed(bool low, Battery value) {
		return {low ? Type::battery_low : Type::battery_normal,
				{.battery = value}};
	}
	static Event barometer_reading(Barometer value) {
		return {Type::barometer_reading, {.barometer = value}};
	}
	static Event fix_lost(Fix value) {
		return {Type::fix_lost, {.fix = value}};
	}
	static Event charging_changed(bool started, Charging value) {
		return {started ? Type::charging_started : Type::charging_stopped,
				{.charging = value}};
	}
	static Event clock_set() { return {Type::clock_set, {}}; }
	static Event adsbee_initialized() { return {Type::adsbee_initialized, {}}; }
	static Event adsbee_reply_window_closed() {
		return {Type::adsbee_reply_window_closed, {}};
	}
	static Event gnss_position(adsbee::GnssPosition value) {
		return {Type::gnss_position, {.gnss_position = value}};
	}
	// Traffic is too large for an Event: a subscriber reads it from the table.
	static Event traffic_changed() { return {Type::traffic_changed, {}}; }
	static Event display_settings_changed() {
		return {Type::display_settings_changed, {}};
	}
};

using Handler = void (*)(const Event&, void* context);

template <typename... Types>
constexpr uint32_t mask_for(Types... types) {
	return ((uint32_t{1} << uint8_t(types)) | ...);
}

struct Subscription {
	uint32_t types;
	Handler handler;

	explicit operator bool() const { return handler; }
	void operator()(const Event& event, void* context) const {
		if (types & mask_for(event.type)) {
			handler(event, context);
		}
	}
};

inline constexpr size_t kMaxSubscribers = 16;

// Any task subscribes. False when the bus is full.
bool subscribe(uint32_t types, Handler handler, void* context = nullptr);
void publish(const Event& event);
}
