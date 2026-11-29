#include "events.hpp"

namespace events {
namespace {
Subscribers<Subscription, kMaxSubscribers> subscribers;
}

bool subscribe(uint32_t types, Handler handler, void* context) {
	return subscribers.add({types, handler}, context);
}

void publish(const Event& event) { subscribers.notify(event); }
}
