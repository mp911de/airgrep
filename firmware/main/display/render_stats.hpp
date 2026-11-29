#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace display {
enum class RenderPhase : uint8_t { idle, render, flush };

struct RenderReading {
	RenderPhase phase{};
	// How long the LVGL thread has reported nothing.
	int64_t silent_us{};
	uint32_t frames{};
	// Frames completed within the last second.
	uint32_t fps{};
	uint32_t render_us{}, longest_render_us{};
	uint32_t flush_us{}, longest_flush_us{};
};

// What the LVGL thread reports of its frames. A frame renders, and flushes
// each of its areas. The render time of a frame excludes its flushes. The
// longest times are those of the frames kept, the last kFramesKept.
class RenderStats {
   public:
	static constexpr size_t kFramesKept = 64;

	void enter(RenderPhase phase, int64_t now_us);
	// The LVGL thread runs, in whatever phase it is.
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
