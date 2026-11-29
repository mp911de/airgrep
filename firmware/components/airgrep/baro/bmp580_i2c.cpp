#include "bmp580_i2c.hpp"

namespace barometer {
namespace {
constexpr int32_t kData24SignBit = 1 << 23;
constexpr int32_t kData24Range = 1 << 24;
constexpr float kPressurePaPerLsb = 1.0f / 64;
constexpr float kTemperatureCPerLsb = 1.0f / 65536;
constexpr float kPaPerHPa = 100;

int32_t signed24(uint8_t xlsb, uint8_t lsb, uint8_t msb) {
	auto raw = static_cast<int32_t>(uint32_t(xlsb) | (uint32_t(lsb) << 8) |
									(uint32_t(msb) << 16));
	if (raw & kData24SignBit) {
		raw -= kData24Range;
	}
	return raw;
}
}

Iir decode_iir(uint8_t raw) {
	return {(1u << (raw & kIirFieldMask)) - 1,
			(1u << ((raw >> kIirPressureShift) & kIirFieldMask)) - 1};
}

Osr decode_osr(uint8_t raw) {
	return {1u << (raw & kOsrFieldMask),
			1u << ((raw >> kOsrPressureShift) & kOsrFieldMask),
			bool(raw & kOsrPressureEnable)};
}

Odr decode_odr(uint8_t raw) {
	return {unsigned(raw & kOdrPowerModeMask),
			unsigned((raw >> kOdrRateShift) & kOdrRateMask),
			bool(raw & kOdrDeepDisable)};
}

NvmStatus decode_status(uint8_t raw) {
	return {bool(raw & kStatusNvmReady), bool(raw & kStatusNvmError),
			bool(raw & kStatusNvmCommandError)};
}

float decode_temperature(uint8_t xlsb, uint8_t lsb, uint8_t msb) {
	return static_cast<float>(signed24(xlsb, lsb, msb)) * kTemperatureCPerLsb;
}

float decode_pressure(uint8_t xlsb, uint8_t lsb, uint8_t msb) {
	return static_cast<float>(signed24(xlsb, lsb, msb)) * kPressurePaPerLsb /
		   kPaPerHPa;
}
}
