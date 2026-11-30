#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "../../main/usb/usb_constants.h"
#include "../remote/connection_phase.h"

// Run airgrep_devices and airgrep_disconnect on a background queue.

#ifdef __cplusplus
extern "C" {
#endif

#define AIRGREP_EMULATED "000000000000"

typedef struct {
	char serial[16];
	bool data;
} airgrep_device;

// The problem is why the bus could not be listed, or empty.
size_t airgrep_devices(airgrep_device* devices, size_t capacity,
					   char problem[256]);

typedef struct airgrep_connection airgrep_connection;

typedef struct {
	airgrep_phase phase;
	char error[256];
	bool readable;
	uint64_t uptime_seconds;
	char firmware[128], board[128], chip[128];
	// Health bits, and their names separated by commas.
	uint32_t health;
	bool health_failure;
	char health_names[256];
	char mode[16];
	uint8_t cpu_core0, cpu_core1, cpu_overall;
	uint32_t internal_free, internal_minimum, internal_total;
	uint32_t psram_free, psram_minimum, psram_total;
	uint64_t pictures_read;
	double last_picture_read_ms;
} airgrep_status;

// Starts talking to a device. Never fails here: a device that does not
// answer shows as an ended connection with its reason.
airgrep_connection* airgrep_connect(const char* serial);
// Ends the conversation and frees the connection: no call may name it again,
// a display that follows it has to stop first. Waits for a request that is on
// its way, up to a few seconds with a silent device.
void airgrep_disconnect(const airgrep_connection* connection);
void airgrep_status_of(const airgrep_connection* connection,
					   airgrep_status* status);
void airgrep_watch(airgrep_connection* connection, uint32_t interval_ms);
// The newest picture as text, NULL while there is no picture. Valid until the
// next call for this connection.
const char* airgrep_data_text(airgrep_connection* connection);
// Either restart ends the connection.
void airgrep_reboot(airgrep_connection* connection);
void airgrep_enter_bootloader(airgrep_connection* connection);

void airgrep_reset_settings(airgrep_connection* connection);

#ifdef __cplusplus
}
#endif
