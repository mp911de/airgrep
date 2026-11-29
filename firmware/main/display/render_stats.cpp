#include "render_stats.hpp"

#include <algorithm>

namespace display {
void RenderStats::enter(RenderPhase phase, int64_t now_us) {
	if (phase_ == RenderPhase::idle && phase == RenderPhase::render) {
		frame_started_us_ = now_us;
		flushed_us_ = 0;
	} else if (phase == RenderPhase::flush) {
		flush_started_us_ = now_us;
	} else if (phase_ == RenderPhase::flush) {
		flushed_us_ += static_cast<uint32_t>(now_us - flush_started_us_);
	}
	if (phase_ != RenderPhase::idle && phase == RenderPhase::idle) {
		const auto frame_us = static_cast<uint32_t>(now_us - frame_started_us_);
		kept_[frames_++ % kFramesKept] = {.ended_us = now_us,
										  .render_us = frame_us - flushed_us_,
										  .flush_us = flushed_us_};
	}
	phase_ = phase;
	reported_us_ = now_us;
}

RenderReading RenderStats::read(int64_t now_us) const {
	RenderReading reading{
		.phase = phase_, .silent_us = now_us - reported_us_, .frames = frames_};
	const size_t kept = std::min<size_t>(frames_, kFramesKept);
	for (size_t i = 0; i < kept; i++) {
		const Frame& frame = kept_[i];
		reading.fps += now_us - frame.ended_us < 1'000'000;
		reading.longest_render_us =
			std::max(reading.longest_render_us, frame.render_us);
		reading.longest_flush_us =
			std::max(reading.longest_flush_us, frame.flush_us);
	}
	if (kept) {
		const Frame& last = kept_[(frames_ - 1) % kFramesKept];
		reading.render_us = last.render_us;
		reading.flush_us = last.flush_us;
	}
	return reading;
}
}
