#pragma once

#include "esp_err.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"

template <typename State>
class LockedState {
   public:
	template <typename F>
	static void update(F f) {
		State& state = storage();
		const Guard guard;
		f(state);
	}

	static State copy() {
		State result;
		update([&](const State& state) { result = state; });
		return result;
	}

	static void record_error(esp_err_t result) {
		const int64_t now = esp_timer_get_time();
		update([&](State& state) {
			state.last_error = result;
			state.error_us = now;
		});
	}

   private:
	inline static portMUX_TYPE mutex_ = portMUX_INITIALIZER_UNLOCKED;
	struct Guard {
		Guard() { portENTER_CRITICAL(&mutex_); }
		~Guard() { portEXIT_CRITICAL(&mutex_); }
		Guard(const Guard&) = delete;
		Guard& operator=(const Guard&) = delete;
		Guard(Guard&&) = delete;
		Guard& operator=(Guard&&) = delete;
	};

	static State& storage() {
		static State state;
		return state;
	}
};
