#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "driver/i2c_master.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// Shared 3.3 V bus, external pull-ups on the carrier.
#define I2C_BUS_SPEED 400000

esp_err_t i2c_bus_init(void);
i2c_master_bus_handle_t i2c_bus_handle(void);
esp_err_t i2c_bus_add_if_present(uint8_t address,
								 i2c_master_dev_handle_t* device);

#ifdef __cplusplus
}
#endif
