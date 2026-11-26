#pragma once

#include <cstring>

#include "display/render_study.h"
#include "esp_heap_caps.h"
#include "esp_rom_crc.h"
#include "lvgl.h"

namespace hwtest::render {
// The headless panel always owns one full RGB565 framebuffer in PSRAM.
class StudyBuffer {
   public:
	StudyBuffer(lv_display_t* panel, unsigned mask,
				void (*after_tile)() = nullptr)
		: panel_(panel),
		  frame_(lv_display_get_buf_active(panel)->data),
		  frame_size_(lv_display_get_buf_active(panel)->data_size),
		  stride_(lv_display_get_buf_active(panel)->header.stride),
		  previous_flush_(lv_display_get_flush_cb(panel)),
		  previous_data_(lv_display_get_driver_data(panel)),
		  after_tile_(after_tile) {
		if (mask & RENDER_STUDY_INTERNAL_BUFFER) {
			const uint32_t size = stride_ * 16;
			scratch_ = heap_caps_aligned_alloc(
				LV_DRAW_BUF_ALIGN, size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
			valid_ = scratch_ != nullptr;
			if (valid_) {
				lv_display_set_driver_data(panel_, this);
				lv_display_set_flush_cb(panel_, flush);
				lv_display_set_buffers(panel_, scratch_, nullptr, size,
									   LV_DISPLAY_RENDER_MODE_PARTIAL);
			}
		}
	}
	StudyBuffer(const StudyBuffer&) = delete;
	StudyBuffer& operator=(const StudyBuffer&) = delete;
	StudyBuffer(StudyBuffer&&) = delete;
	StudyBuffer& operator=(StudyBuffer&&) = delete;
	~StudyBuffer() {
		if (scratch_) {
			lv_display_set_buffers(panel_, frame_, nullptr, frame_size_,
								   LV_DISPLAY_RENDER_MODE_DIRECT);
			lv_display_set_flush_cb(panel_, previous_flush_);
			lv_display_set_driver_data(panel_, previous_data_);
			heap_caps_free(scratch_);
		}
	}
	[[nodiscard]] bool valid() const { return valid_; }
	[[nodiscard]] uint32_t checksum() const {
		return esp_rom_crc32_le(0, frame_, frame_size_);
	}

   private:
	lv_display_t* panel_;
	uint8_t* frame_;
	uint32_t frame_size_;
	uint32_t stride_;
	lv_display_flush_cb_t previous_flush_;
	void* previous_data_;
	void (*after_tile_)();
	bool valid_ = true;
	void* scratch_{};

	static void flush(lv_display_t* panel, const lv_area_t* area,
					  uint8_t* pixels) {
		auto& buffer =
			*static_cast<StudyBuffer*>(lv_display_get_driver_data(panel));
		const auto src_stride = lv_display_get_buf_active(panel)->header.stride;
		const size_t width = lv_area_get_width(area) * sizeof(uint16_t);
		auto* dest = buffer.frame_ + area->y1 * buffer.stride_ +
					 area->x1 * sizeof(uint16_t);
		for (int32_t row = area->y1; row <= area->y2; ++row) {
			std::memcpy(dest, pixels, width);
			if (row < area->y2) {
				dest += buffer.stride_;
				pixels += src_stride;
			}
		}
		lv_display_flush_ready(panel);
		if (buffer.after_tile_) {
			buffer.after_tile_();
		}
	}
};
}
