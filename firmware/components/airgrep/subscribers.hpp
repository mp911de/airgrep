#pragma once

#include <atomic>
#include <cstddef>

// A fixed list of handlers. Any task adds, any task notifies. A handler may
// add.
template <typename Handler, size_t Capacity>
class Subscribers {
   public:
	// False when the list is full.
	bool add(Handler handler, void* context) {
		if (!handler) {
			return false;
		}
		size_t index = claimed_.load(std::memory_order_relaxed);
		do {
			if (index == Capacity) {
				return false;
			}
		} while (!claimed_.compare_exchange_weak(index, index + 1,
												 std::memory_order_acq_rel));
		Entry& entry = entries_[index];
		entry.handler = handler;
		entry.context = context;
		entry.ready.store(true, std::memory_order_release);
		return true;
	}

	template <typename... Args>
	void notify(const Args&... args) {
		const size_t claimed = claimed_.load(std::memory_order_acquire);
		for (size_t i = 0; i < claimed; i++) {
			const Entry& entry = entries_[i];
			if (entry.ready.load(std::memory_order_acquire)) {
				entry.handler(args..., entry.context);
			}
		}
	}

   private:
	struct Entry {
		Handler handler{};
		void* context{};
		std::atomic<bool> ready{false};
	};

	Entry entries_[Capacity];
	std::atomic<size_t> claimed_{0};
};
