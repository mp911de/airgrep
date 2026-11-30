// Compiled only into the two headless benchmark images.
static void final_bounds(lv_event_t* event) {
	auto& full = *static_cast<unsigned*>(lv_event_get_user_data(event));
	auto& area = *static_cast<const lv_area_t*>(lv_event_get_param(event));
	if (area.x1 == 0 && area.y1 == 0 && area.x2 == 799 && area.y2 == 479) {
		++full;
	}
}

static void final_dump(Output& output, const uint16_t* pixels, size_t size) {
	constexpr char hex[] = "0123456789abcdef";
	char packet[97]{};
	unsigned used = 0;
	for (size_t pos = 0; pos < size;) {
		const uint16_t color = pixels[pos];
		size_t count = 1;
		while (pos + count < size && count < 65535 &&
			   pixels[pos + count] == color) {
			++count;
		}
		const uint32_t run = (static_cast<uint32_t>(count) << 16) | color;
		for (int shift = 28; shift >= 0; shift -= 4) {
			packet[used++] = hex[(run >> shift) & 15];
		}
		if (used == sizeof(packet) - 1 || pos + count == size) {
			packet[used] = '\0';
			output.print("pixels %s\n", packet);
			used = 0;
		}
		pos += count;
	}
}

static bool final_frames(Output& output, lv_display_t* panel) {
	const auto* buf = lv_display_get_buf_active(panel);
	if (!buf || buf->data_size != 800 * 480 * 2 || buf->header.stride != 1600 ||
		lv_display_get_color_format(panel) != LV_COLOR_FORMAT_RGB565 ||
		lv_display_get_render_mode(panel) != LV_DISPLAY_RENDER_MODE_DIRECT) {
		return false;
	}

	esp_pm_config_t previous_clock{};
	ESP_ERROR_CHECK(esp_pm_get_configuration(&previous_clock));
	const esp_pm_config_t clock{.max_freq_mhz = CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ,
								.min_freq_mhz = CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ,
								.light_sleep_enable = false};
	ESP_ERROR_CHECK(esp_pm_configure(&clock));
	char sha[65]{};
	const auto* desc = esp_app_get_description();
	for (unsigned i = 0; i < 32; ++i) {
		std::snprintf(sha + 2 * i, 3, "%02x", desc->app_elf_sha256[i]);
	}
	output.print(
		"final_config elf %s cpu_mhz %u psram_mhz %u line_bytes %u dcache_kib "
		"%u\n",
		sha, (unsigned)(esp_clk_cpu_freq() / 1000000), CONFIG_SPIRAM_SPEED,
#if CONFIG_IDF_TARGET_ESP32P4
		CONFIG_CACHE_L2_CACHE_LINE_SIZE, CONFIG_CACHE_L2_CACHE_SIZE / 1024U);
#else
		CONFIG_ESP32S3_DATA_CACHE_LINE_SIZE,
		CONFIG_ESP32S3_DATA_CACHE_SIZE / 1024U);
#endif
	final_study::Scenes fixture(panel);
	Measurement sample;
	const Run run(panel, sample);
	unsigned full = 0;
	lv_display_add_event_cb(panel, final_bounds, LV_EVENT_FLUSH_START, &full);
	bool ok = true;
	for (const auto& scene : final_study::scenes) {
		if (!fixture.show(scene)) {
			output.print("final_setup_failed %s\n", scene.id);
			ok = false;
			break;
		}
		lv_timer_pause(lv_display_get_refr_timer(panel));
		std::array<unsigned, 12> durations{};
		bool accepted = true;
		auto draw = [&](unsigned& us) {
			vTaskDelay(1);
			const auto before = sample.frames;
			full = 0;
			lv_obj_invalidate(lv_display_get_screen_active(panel));
			lv_refr_now(panel);
			us = static_cast<unsigned>(sample.last.count());
			accepted &=
				sample.frames == before + 1 && full == 1 && us > 0 &&
				esp_clk_cpu_freq() == CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ * 1000000;
		};
		for (auto& us : durations) {
			draw(us);
		}
		const auto timed_crc = esp_rom_crc32_le(0, buf->data, buf->data_size);
		unsigned capture_us{};
		draw(capture_us);
		for (unsigned i = 0; i < 10; ++i) {
			output.print("final_sample %s %u %u\n", scene.id, i + 1,
						 durations[i + 2]);
		}
		const auto crc = esp_rom_crc32_le(0, buf->data, buf->data_size);
		accepted &= timed_crc == crc;
		output.print("final_frame %s %08lx %u %u %u\n", scene.id,
					 static_cast<unsigned long>(crc), accepted,
					 durations.front(), durations[1]);
		final_dump(output, reinterpret_cast<const uint16_t*>(buf->data),
				   buf->data_size / 2);
		output.print("final_end %s\n", scene.id);
		ok &= accepted;
	}
	lv_display_remove_event_cb_with_user_data(panel, final_bounds, &full);
	ESP_ERROR_CHECK(esp_pm_configure(&previous_clock));
	return ok;
}
