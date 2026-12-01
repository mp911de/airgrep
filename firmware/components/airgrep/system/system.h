#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "power_mode.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t system_init(void);
power_mode_t system_mode(void);
uint32_t system_health(void);
void system_watch_conflict_engine(bool (*last_step_failed)(void));

#ifdef __cplusplus
}
#endif
