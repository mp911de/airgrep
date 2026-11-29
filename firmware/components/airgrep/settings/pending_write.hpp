#pragma once

#include <cstdint>

namespace settings {
inline constexpr int64_t kWriteDelayUs = 10'000'000;

// The write of settings that are in use and not stored yet. It is due
// kWriteDelayUs after the last change, so a row of changes is one write. It
// takes the time from its caller and locks nothing. write stores the settings
// in use and returns whether it did.
class PendingWrite {
   public:
	void write_later(int64_t now_us) {
		pending_ = true;
		due_us_ = now_us + kWriteDelayUs;
	}

	void cancel() { pending_ = false; }

	// A write that fails is due again a delay later.
	void poll(int64_t now_us, auto write) {
		if (pending_ && now_us >= due_us_ && !flush(write)) {
			due_us_ = now_us + kWriteDelayUs;
		}
	}

	// False while a write is still pending.
	bool flush(auto write) {
		if (pending_ && write()) {
			pending_ = false;
		}
		return !pending_;
	}

   private:
	bool pending_ = false;
	int64_t due_us_ = 0;
};
}
