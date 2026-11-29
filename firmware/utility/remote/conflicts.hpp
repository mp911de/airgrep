#pragma once

#include <memory>
#include <mutex>

#include "daidalus/monitor.hpp"
#include "loop.hpp"

namespace remote {
// Whether both hold the same Targets at the same alert levels and, with
// show_bands, the same Bands. The time to a conflict is not compared.
bool same_conflicts(const conflicts::StateData& before,
					const conflicts::StateData& after, bool show_bands);

class Conflicts {
   public:
	void alert(const conflicts::ConflictInput& sources, bool indicator);
	bool take_latest(conflicts::StateData& state);
	Loop& loop() { return loop_; }

   private:
	struct ConflictSnapshot;
	void alerting(std::shared_ptr<const ConflictSnapshot> snapshot);
	void publish(bool complete);

	std::mutex mutex_;
	std::shared_ptr<const ConflictSnapshot> latest_;
	conflicts::StateData state_;
	bool taken_ = true;
	// Both belong to the loop. The engine works on them outside the lock of
	// the State, which then takes a copy.
	conflicts::Monitor monitor_;
	conflicts::StateData work_;
	std::shared_ptr<const ConflictSnapshot> active_;
	// The last member: it ends before what its Tasks work on.
	Loop loop_;
};
}
