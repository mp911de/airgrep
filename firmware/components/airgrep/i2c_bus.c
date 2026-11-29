#include "i2c_bus.h"

#include "sdkconfig.h"

static i2c_master_bus_handle_t s_bus;

esp_err_t i2c_bus_init(void) {
	if (s_bus) {
		return ESP_OK;
	}
	const i2c_master_bus_config_t config = {
		.i2c_port = CONFIG_AIRGREP_I2C_PORT,
		.sda_io_num = CONFIG_AIRGREP_PIN_SDA,
		.scl_io_num = CONFIG_AIRGREP_PIN_SCL,
		.clk_source = I2C_CLK_SRC_DEFAULT,
		.glitch_ignore_cnt = 7,
#if CONFIG_AIRGREP_I2C_INTERNAL_PULLUPS
		.flags.enable_internal_pullup = true,
#endif
	};
	return i2c_new_master_bus(&config, &s_bus);
}

i2c_master_bus_handle_t i2c_bus_handle(void) { return s_bus; }

esp_err_t i2c_bus_add_if_present(uint8_t address,
								 i2c_master_dev_handle_t* device) {
	if (!s_bus) {
		return ESP_ERR_INVALID_STATE;
	}
	if (*device) {
		return ESP_OK;
	}
	if (i2c_master_probe(s_bus, address, CONFIG_AIRGREP_I2C_TIMEOUT_MS) !=
		ESP_OK) {
		return ESP_ERR_NOT_FOUND;
	}
	const i2c_device_config_t config = {
		.dev_addr_length = I2C_ADDR_BIT_LEN_7,
		.device_address = address,
		.scl_speed_hz = I2C_BUS_SPEED,
	};
	return i2c_master_bus_add_device(s_bus, &config, device);
}
