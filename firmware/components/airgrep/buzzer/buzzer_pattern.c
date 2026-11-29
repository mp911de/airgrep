#include "buzzer_pattern.h"

#include <string.h>

static const buzzer_step_t short_steps[] = {{true, 50, 0}};
static const buzzer_step_t long_steps[] = {{true, 300, 0}};
static const buzzer_step_t double_steps[] = {
	{true, 50, 0}, {false, 50, 0}, {true, 50, 0}};
static const buzzer_step_t alarm_steps[] = {{true, 300, 0}, {false, 300, 0}};
static const buzzer_step_t sweep_steps[] = {
	{true, 50, 3500}, {true, 50, 3600}, {true, 50, 3700}, {true, 50, 3800},
	{true, 50, 3900}, {true, 50, 4000}, {true, 50, 4100}, {true, 50, 4200},
	{true, 50, 4300}, {true, 50, 4400}, {true, 50, 4500},
};
static const buzzer_step_t startup_steps[] = {
	{true, 80, 3200}, {false, 30, 0},   {true, 80, 3600},
	{false, 30, 0},   {true, 80, 4000},
};
#define STEPS(steps) (steps), sizeof(steps) / sizeof((steps)[0])
static const buzzer_scheme_t schemes[] = {
	{"short", STEPS(short_steps), false, false, 100},
	{"long", STEPS(long_steps), false, false, 100},
	{"double", STEPS(double_steps), false, false, 100},
	{"alarm", STEPS(alarm_steps), true, false, 100},
	{"sweep", STEPS(sweep_steps), false, false, 100},
	{"startup", STEPS(startup_steps), false, false, 10},
	{"shutdown", STEPS(startup_steps), false, true, 10},
};
_Static_assert(sizeof schemes / sizeof schemes[0] == BUZZER_SCHEME_COUNT,
			   "scheme count");

const buzzer_scheme_t* buzzer_scheme_find(const char* name) {
	for (size_t i = 0; i < sizeof schemes / sizeof schemes[0]; i++) {
		if (!strcmp(name, schemes[i].name)) {
			return &schemes[i];
		}
	}
	return NULL;
}

const buzzer_scheme_t* buzzer_scheme_at(size_t index) {
	return index < sizeof schemes / sizeof schemes[0] ? &schemes[index] : NULL;
}

const buzzer_step_t* buzzer_scheme_step(const buzzer_scheme_t* scheme,
										size_t played) {
	return &scheme->steps[scheme->backwards ? scheme->count - 1 - played
											: played];
}

uint32_t buzzer_step_frequency(const buzzer_step_t* step,
							   uint32_t requested_hz) {
	return step->hz       ? step->hz
		   : requested_hz ? requested_hz
						  : BUZZER_RESONANCE_HZ;
}

uint32_t buzzer_volume_duty(uint8_t volume, uint32_t full) {
	return full * (volume > 100 ? 100 : volume) / 100;
}
