#include "events/events.hpp"

#define CASE_TAG "[events]"
#include "case.h"

using Bus = Subscribers<events::Subscription, events::kMaxSubscribers>;
using events::Event;
using events::mask_for;
using events::Type;

namespace {
struct Log {
	char text[16]{};
	size_t length = 0;
};

struct Tagged {
	Log* log;
	char tag;
};

void record(const Event&, void* context) {
	auto* tagged = static_cast<Tagged*>(context);
	tagged->log->text[tagged->log->length++] = tagged->tag;
}

void count(const Event&, void* context) { ++*static_cast<int*>(context); }
}

CASE(order, "Subscribers get an event in subscription order") {
	Bus bus;
	Log log;
	Tagged a{&log, 'a'}, b{&log, 'b'}, c{&log, 'c'};
	TEST_ASSERT_TRUE(bus.add({mask_for(Type::traffic_changed), record}, &a));
	TEST_ASSERT_TRUE(bus.add({mask_for(Type::traffic_changed), record}, &b));
	TEST_ASSERT_TRUE(bus.add({mask_for(Type::traffic_changed), record}, &c));
	bus.notify(Event::traffic_changed());
	TEST_ASSERT_EQUAL_STRING("abc", log.text);
}

CASE(filter, "A subscriber gets only the types it asked for") {
	Bus bus;
	int sliders = 0, mode = 0;
	bus.add(
		{mask_for(Type::wifi_switch_changed, Type::mute_switch_changed), count},
		&sliders);
	bus.add({mask_for(Type::mode_changed), count}, &mode);
	bus.notify(Event::wifi_switch_changed({true}));
	bus.notify(Event::mute_switch_changed({false}));
	bus.notify(Event::mode_changed({POWER_MODE_UNKNOWN, POWER_MODE_ON}));
	bus.notify(Event::traffic_changed());
	TEST_ASSERT_EQUAL(2, sliders);
	TEST_ASSERT_EQUAL(1, mode);
}

CASE(no_replay, "A late subscriber gets nothing published before") {
	Bus bus;
	int seen = 0;
	bus.notify(Event::traffic_changed());
	bus.add({mask_for(Type::traffic_changed), count}, &seen);
	TEST_ASSERT_EQUAL(0, seen);
}

CASE(full, "A full bus refuses a subscriber and keeps delivering") {
	Bus bus;
	int seen = 0;
	for (size_t i = 0; i < events::kMaxSubscribers; i++) {
		TEST_ASSERT_TRUE(
			bus.add({mask_for(Type::traffic_changed), count}, &seen));
	}
	TEST_ASSERT_FALSE(bus.add({mask_for(Type::traffic_changed), count}, &seen));
	TEST_ASSERT_FALSE(
		bus.add({mask_for(Type::traffic_changed), nullptr}, nullptr));
	bus.notify(Event::traffic_changed());
	TEST_ASSERT_EQUAL(events::kMaxSubscribers, seen);
}

CASE(nested, "A handler may publish and subscribe") {
	struct Nested {
		Bus bus;
		int inner = 0;
	} nested;
	nested.bus.add({mask_for(Type::mode_changed),
					[](const Event&, void* context) {
						auto* outer = static_cast<Nested*>(context);
						outer->bus.add({mask_for(Type::traffic_changed), count},
									   &outer->inner);
						outer->bus.notify(Event::traffic_changed());
					}},
				   &nested);
	nested.bus.notify(Event::mode_changed({POWER_MODE_UNKNOWN, POWER_MODE_ON}));
	TEST_ASSERT_EQUAL(1, nested.inner);
}
