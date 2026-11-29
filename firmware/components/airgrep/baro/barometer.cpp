#include "barometer.hpp"

#include "earth/atmosphere.hpp"
#include "esp_log.h"
#include "esp_timer.h"
#include "events/events.hpp"
#include "i2c_bus.h"
#include "sdkconfig.h"

namespace barometer {
constexpr const char* tag = "baro";
namespace {
i2c_master_dev_handle_t device;
loop::Handle periodic;
State state;
bool busy;
bool enabled;
unsigned step, generation;
int64_t ready_us;

void fail_poll(esp_err_t result) {
	int64_t now = esp_timer_get_time();
	State::update([&](State& shared) {
		shared.last_error = result;
		shared.error_us = now;
		shared.configured = false;
	});
	busy = false;
}

void stop(esp_err_t result) {
	fail_poll(result);
	loop::cancel(periodic);
	periodic = {};
}

esp_err_t read(uint8_t reg, uint8_t* bytes, size_t length = 1) {
	return i2c_master_transmit_receive(device, &reg, 1, bytes, length,
									   CONFIG_AIRGREP_I2C_TIMEOUT_MS);
}

esp_err_t write(uint8_t reg, uint8_t value) {
	const uint8_t bytes[] = {reg, value};
	return i2c_master_transmit(device, bytes, sizeof bytes,
							   CONFIG_AIRGREP_I2C_TIMEOUT_MS);
}

void submit_step(const char* name,
				 loop::Result (*action)(loop::Handle, loop::Value&),
				 uint32_t delay = 0) {
	const unsigned current = generation;
	const loop::Task task{
		name, [current, action](loop::Handle handle, loop::Value& value) {
			if (current != generation) {
				return loop::Result::done;
			}
			return action(handle, value);
		}};
	const loop::Handle handle =
		delay ? loop::schedule(delay, task) : loop::submit(task);
	if (!handle.valid()) {
		fail_poll(ESP_ERR_NO_MEM);
	}
}

// NVM status only means something in standby, so the live poll reads data
// alone.
loop::Result read_measurement(loop::Handle, loop::Value&) {
	const esp_err_t result =
		read(kRegTempDataXlsb, state.data, sizeof state.data);
	if (result != ESP_OK) {
		fail_poll(result);
		return loop::Result::done;
	}
	state.temperature_c =
		decode_temperature(state.data[kDataTemperatureOffset],
						   state.data[kDataTemperatureOffset + 1],
						   state.data[kDataTemperatureOffset + 2]);
	state.pressure_hpa = decode_pressure(state.data[kDataPressureOffset],
										 state.data[kDataPressureOffset + 1],
										 state.data[kDataPressureOffset + 2]);
	state.altitude_m = earth::pressure_altitude_m(state.pressure_hpa);
	state.updated_us = esp_timer_get_time();
	State::update([](State& shared) { shared = state; });
	busy = false;
	events::publish(events::Event::barometer_reading(
		{state.pressure_hpa, state.temperature_c, state.altitude_m}));
	return loop::Result::done;
}

loop::Result configure(loop::Handle, loop::Value&) {
	esp_err_t result = ESP_OK;
	// A mode change needs tstandby before the next configuration write.
	uint32_t wait_ms = 0;
	switch (step++) {
		// Deep standby powers the NVM down, so leave it before checking
		// nvm_rdy.
		case 0:
			result = write(kRegOdrConfig, kOdrConfigStandby | kOdrDeepDisable);
			wait_ms = kStartupMs;
			break;
		case 1:
			result = read(kRegStatus, &state.raw_status);
			if (result == ESP_OK) {
				state.nvm = decode_status(state.raw_status);
				if (!state.nvm.ready || state.nvm.error ||
					state.nvm.command_error) {
					ESP_LOGW(tag, "STATUS 0x%02X: NVM not ready or in error",
							 state.raw_status);
					result = ESP_ERR_INVALID_RESPONSE;
				}
			}
			break;
		case 2:
			result = read(kRegIntConfig, &state.raw_int);
			break;
		case 3:
			result = write(kRegFifoSel, 0);
			break;
		case 4:
			result = write(kRegDspIir, 0);
			break;
		case 5:
			result = write(kRegIntConfig,
						   (state.raw_int | kIntEnable) & ~kIntOpenDrain);
			break;
		case 6: {
			const uint8_t bytes[] = {
				kRegOsrConfig,
				uint8_t(kOsrConfig | (enabled ? kOsrPressureEnable : 0)),
				enabled ? kOdrConfigNormal : kOdrConfigStandby};
			result = i2c_master_transmit(device, bytes, sizeof bytes,
										 CONFIG_AIRGREP_I2C_TIMEOUT_MS);
			wait_ms = kStartupMs;
			break;
		}
		case 7: {
			uint8_t config[kRegFifoSel - kRegIntConfig + 1];
			result = read(kRegIntConfig, config, sizeof config);
			if (result == ESP_OK) {
				state.raw_int = config[0];
				state.raw_fifo = config[kRegFifoSel - kRegIntConfig];
			}
			break;
		}
		case 8: {
			uint8_t config[kRegOsrEff - kRegOsrConfig + 1];
			result = read(kRegOsrConfig, config, sizeof config);
			if (result == ESP_OK) {
				state.raw_osr = config[0];
				state.raw_odr = config[kRegOdrConfig - kRegOsrConfig];
				state.raw_osr_eff = config[kRegOsrEff - kRegOsrConfig];
			}
			break;
		}
		default:
			result = read(kRegDspIir, &state.raw_iir);
			break;
	}
	if (result != ESP_OK) {
		stop(result);
		return loop::Result::done;
	}
	if (step < 10) {
		submit_step("baro configure", configure, wait_ms);
		return loop::Result::done;
	}
	state.osr = decode_osr(state.raw_osr);
	state.odr = decode_odr(state.raw_odr);
	state.iir = decode_iir(state.raw_iir);
	const uint8_t wanted_odr = enabled ? kOdrConfigNormal : kOdrConfigStandby;
	const uint8_t wanted_osr = kOsrConfig | (enabled ? kOsrPressureEnable : 0);
	if (state.raw_osr != wanted_osr || state.raw_odr != wanted_odr ||
		state.raw_iir != 0 || state.raw_fifo != 0 ||
		(enabled && state.raw_osr_eff != (kOsrEffectiveValid | kOsrConfig)) ||
		(state.raw_int & (kIntEnable | kIntOpenDrain)) != kIntEnable) {
		ESP_LOGW(tag,
				 "readback INT 0x%02X OSR 0x%02X ODR 0x%02X, wanted ODR 0x%02X",
				 state.raw_int, state.raw_osr, state.raw_odr, wanted_odr);
		stop(ESP_ERR_INVALID_RESPONSE);
		return loop::Result::done;
	}
	state.configured = true;
	state.status = enabled ? Status::ok : Status::off;
	state.last_error = ESP_OK;
	State::update([](State& shared) { shared = state; });
	if (enabled) {
		submit_step("baro sample", read_measurement, kFirstSampleMs);
	} else {
		busy = false;
	}
	return loop::Result::done;
}

loop::Result standby(loop::Handle, loop::Value&) {
	const esp_err_t result = write(kRegOdrConfig, kOdrConfigStandby);
	if (result != ESP_OK) {
		stop(result);
	} else {
		// Stop conversions before changing standby-only fields such as
		// deep_dis.
		submit_step("baro standby", configure, kStandbyMs);
	}
	return loop::Result::done;
}

esp_err_t read_identity() {
	const esp_err_t result = read(kRegChipId, &state.chip_id);
	if (result != ESP_OK) {
		return result;
	}
	if (state.chip_id != kChipIdBmp580) {
		return ESP_ERR_INVALID_RESPONSE;
	}
	state.identity_known = true;
	state.status = Status::ok;
	return ESP_OK;
}

loop::Result read_identity_step(loop::Handle, loop::Value&) {
	const esp_err_t result = read_identity();
	if (result != ESP_OK) {
		stop(result);
		return loop::Result::done;
	}
	State::update([](State& shared) { shared = state; });
	submit_step("baro configure", standby);
	return loop::Result::done;
}

loop::Result poll_barometer(loop::Handle, loop::Value&) {
	if (busy || esp_timer_get_time() < ready_us) {
		return loop::Result::done;
	}
	state = State::copy();
	if (state.configured && !enabled) {
		return loop::Result::done;
	}
	busy = true;
	step = 0;
	submit_step("baro poll", !state.identity_known ? read_identity_step
							 : state.configured    ? read_measurement
												   : standby);
	return loop::Result::done;
}
}

namespace {
void on_mode(const events::Event& event, void*) {
	const bool value = event.data.mode.to == POWER_MODE_ON;
	if (enabled == value) {
		return;
	}
	enabled = value;
	++generation;
	busy = false;
	State::update([](State& shared) {
		shared.configured = false;
		shared.updated_us = 0;
	});
	if (device && periodic.valid()) {
		step = 0;
		state = State::copy();
		busy = true;
		submit_step("baro mode", standby,
					esp_timer_get_time() < ready_us ? kStartupMs : 0);
	}
}

Completion init_complete;

void finish_init(esp_err_t result) {
	if (result != ESP_OK && result != ESP_ERR_NOT_FOUND) {
		fail_poll(result);
	}
	if (init_complete) {
		init_complete(result);
	}
}

loop::Result identify_at_init(loop::Handle, loop::Value&) {
	state = State::copy();
	const esp_err_t result = read_identity();
	if (result != ESP_OK) {
		finish_init(result);
		return loop::Result::done;
	}
	State::update([](State& shared) { shared = state; });
	periodic =
		loop::schedule_periodic(kPollPeriodMs, {"baro poll", poll_barometer});
	if (periodic.valid()) {
		busy = true;
		step = 0;
		submit_step("baro configure", standby);
	}
	finish_init(periodic.valid() ? ESP_OK : ESP_ERR_NO_MEM);
	return loop::Result::done;
}

loop::Result probe(loop::Handle, loop::Value&) {
	esp_err_t result = i2c_bus_add_if_present(kI2cAddress, &device);
	if (result == ESP_ERR_NOT_FOUND) {
		State::update([](State& shared) { shared.status = Status::off; });
	}
	if (result == ESP_OK &&
		!loop::submit({"baro identity", identify_at_init}).valid()) {
		result = ESP_ERR_NO_MEM;
	}
	if (result != ESP_OK) {
		finish_init(result);
	}
	return loop::Result::done;
}
}

esp_err_t prepare() {
	return events::subscribe(events::mask_for(events::Type::mode_changed),
							 on_mode)
			   ? ESP_OK
			   : ESP_ERR_NO_MEM;
}

void init(Completion complete) {
	if (periodic.valid()) {
		return;
	}
	init_complete = complete;
	if (!loop::schedule(kStartupMs, {"baro probe", probe}).valid()) {
		finish_init(ESP_ERR_NO_MEM);
	}
}

esp_err_t reset() {
	const bool queued =
		loop::submit(
			{"baro reset",
			 [](loop::Handle, loop::Value&) {
				 esp_err_t result = device ? write(kRegCmd, kCmdSoftReset)
										   : ESP_ERR_INVALID_STATE;
				 if (result == ESP_ERR_INVALID_RESPONSE) {
					 result = ESP_OK;
				 }
				 ++generation;
				 busy = false;
				 ready_us = esp_timer_get_time() + int64_t{kStartupMs} * 1000;
				 if (result == ESP_OK) {
					 State::update([](State& shared) { shared = State{}; });
					 if (!periodic.valid()) {
						 periodic = loop::schedule_periodic(
							 kPollPeriodMs, {"baro poll", poll_barometer});
						 if (!periodic.valid()) {
							 result = ESP_ERR_NO_MEM;
							 fail_poll(result);
						 }
					 }
				 } else {
					 State::update([](State& shared) {
						 shared.identity_known = false;
						 shared.configured = false;
					 });
					 fail_poll(result);
				 }
				 return loop::Result::done;
			 }})
			.valid();
	return queued ? ESP_OK : ESP_ERR_NO_MEM;
}
}
