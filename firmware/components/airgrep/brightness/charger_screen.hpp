#pragma once

#include <cstdint>

namespace brightness {
inline constexpr uint32_t kChargerScreenMs = 10'000;

class ChargerScreen {
   public:
	// Milliseconds of one clock, which may wrap.
	constexpr bool shown(bool charger, bool touched, uint32_t causes,
						 uint32_t now_ms) {
		const bool wake =
			!charger || !charger_ || touched || (causes & ~causes_) != 0;
		charger_ = charger;
		causes_ = causes;
		if (wake) {
			since_ms_ = now_ms;
			shown_ = true;
		} else if (now_ms - since_ms_ >= kChargerScreenMs) {
			shown_ = false;
		}
		return shown_;
	}

   private:
	bool charger_ = false, shown_ = true;
	uint32_t causes_ = 0;
	uint32_t since_ms_ = 0;
};
}
