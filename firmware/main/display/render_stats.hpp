#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace display {
enum class RenderPhase : uint8_t { idle, render, flush };

struct RenderReading {
	RenderPhase phase{};
	int64_t silent_us{};
	uint32_t frames{};
	uint32_t fps{};
	uint32_t render_us{}, longest_render_us{};
	uint32_t flush_us{}, longest_flush_us{};
};

class RenderStats {
   public:
	static constexpr size_t kFramesKept = 64;

	void enter(RenderPhase phase, int64_t now_us);
	void alive(int64_t now_us) { reported_us_ = now_us; }
	RenderReading read(int64_t now_us) const;

   private:
	struct Frame {
		int64_t ended_us{};
		uint32_t render_us{}, flush_us{};
	};

	RenderPhase phase_{};
	int64_t reported_us_{}, frame_started_us_{}, flush_started_us_{};
	uint32_t flushed_us_{}, frames_{};
	std::array<Frame, kFramesKept> kept_{};
};
}
