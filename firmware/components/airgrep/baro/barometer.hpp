#pragma once

#include <cstddef>

#include "bmp580_i2c.hpp"
#include "device.h"
#include "esp_err.h"
#include "locked_state.hpp"
#include "loop.hpp"

namespace barometer {
inline constexpr int kI2cAddress = 0x46;
inline constexpr int kStartupMs = 4;
inline constexpr int kStandbyMs = 3;
inline constexpr int kPollPeriodMs = 500;
inline constexpr int kFirstSampleMs = 12;
// BMP580 datasheet: register map section 7, soft reset 4.3.10, timings
// table 4.
constexpr uint8_t kRegChipId = 0x01;
constexpr uint8_t kRegIntConfig = 0x14;
constexpr uint8_t kRegFifoSel = 0x18;
constexpr uint8_t kRegTempDataXlsb = 0x1d;
constexpr uint8_t kRegStatus = 0x28;
constexpr uint8_t kRegDspIir = 0x31;
constexpr uint8_t kRegOsrConfig = 0x36;
constexpr uint8_t kRegOdrConfig = 0x37;
constexpr uint8_t kRegOsrEff = 0x38;
constexpr uint8_t kRegCmd = 0x7e;
constexpr uint8_t kChipIdBmp580 = 0x50;
constexpr uint8_t kCmdSoftReset = 0xb6;
constexpr uint8_t kIntOpenDrain = 1 << 2;
constexpr uint8_t kIntEnable = 1 << 3;
constexpr uint8_t kPowerModeStandby = 0;
constexpr uint8_t kPowerModeNormal = 1;
constexpr uint8_t kOdrRate2Hz = 0x1b;
constexpr uint8_t kOdrConfigStandby =
	kOdrRate2Hz << kOdrRateShift | kPowerModeStandby;
constexpr uint8_t kOdrConfigNormal =
	kOdrRate2Hz << kOdrRateShift | kPowerModeNormal;
constexpr uint8_t kOsrConfig = 3 << kOsrPressureShift | 1;
constexpr uint8_t kOsrEffectiveValid = 1 << 7;

struct State : StateData, LockedState<State> {};

using Completion = loop::Callable<void(esp_err_t)>;
esp_err_t prepare();
void init(Completion complete);
esp_err_t reset();
}
