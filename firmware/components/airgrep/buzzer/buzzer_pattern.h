#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
	BUZZER_MUTE_UNKNOWN,
	BUZZER_MUTE_ON,
	BUZZER_MUTE_OFF
} buzzer_mute_t;
typedef struct {
	bool on;
	uint32_t ms, hz;
} buzzer_step_t;
typedef struct {
	const char* name;
	const buzzer_step_t* steps;
	size_t count;
	bool repeat;
	bool backwards;
	// Percent of the 50 % duty. Amplitude follows sin(pi x duty), so 10 is
	// about 16 dB down.
	uint8_t volume;
} buzzer_scheme_t;

#define BUZZER_SCHEME_COUNT 7
#define BUZZER_RESONANCE_HZ 4000

const buzzer_scheme_t* buzzer_scheme_find(const char* name);
const buzzer_scheme_t* buzzer_scheme_at(size_t index);
const buzzer_step_t* buzzer_scheme_step(const buzzer_scheme_t* scheme,
										size_t played);
uint32_t buzzer_step_frequency(const buzzer_step_t* step,
							   uint32_t requested_hz);
uint32_t buzzer_volume_duty(uint8_t volume, uint32_t full);

#ifdef __cplusplus
}
#endif
