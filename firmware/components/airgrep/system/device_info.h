#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
	uint16_t revision;
	uint8_t cores;
	uint8_t package;
	uint8_t flash_cap, psram_cap, psram_vendor;
	uint32_t flash_jedec_id;
	uint32_t detected_flash_bytes;
	size_t psram_bytes;
	uint8_t factory_mac[6];
	char device_id[8 + 12 + 1];
} device_info_t;

const device_info_t* device_info(void);
const char* device_serial(void);
const char* device_board_name(void);
const char* device_variant(void);
const char* device_reset_reason(void);
void device_firmware_format(char* out, size_t size);
void device_chip_format(char* out, size_t size);
void device_info_print(int label_width);

#ifdef __cplusplus
}
#endif
