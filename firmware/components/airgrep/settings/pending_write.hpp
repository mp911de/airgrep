#pragma once

#include <cstdint>

namespace settings {
inline constexpr int64_t kWriteDelayUs = 10'000'000;

class PendingWrite {
   public:
	void write_later(int64_t now_us) {
		pending_ = true;
		due_us_ = now_us + kWriteDelayUs;
	}

	void cancel() { pending_ = false; }

	void poll(int64_t now_us, auto write) {
		if (pending_ && now_us >= due_us_ && !flush(write)) {
			due_us_ = now_us + kWriteDelayUs;
		}
	}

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
