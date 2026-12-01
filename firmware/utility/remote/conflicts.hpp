#pragma once

#include <memory>
#include <mutex>

#include "daidalus/monitor.hpp"
#include "loop.hpp"

namespace remote {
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
	conflicts::Monitor monitor_;
	conflicts::StateData work_;
	std::shared_ptr<const ConflictSnapshot> active_;
	Loop loop_;
};
}
