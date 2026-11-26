#ifndef AIRGREP_RADAR_RECOVERY_STUDY_H
#define AIRGREP_RADAR_RECOVERY_STUDY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The benchmark uses these between frames on the renderer's owning task. */
extern bool radar_recovery_study_omit;
void radar_recovery_study_release(void);
size_t radar_recovery_study_bytes(void);
typedef struct {
    int64_t (*now_us)(void);
    uint64_t clear_us, rings_us, spokes_us, submit_us;
} radar_recovery_profile_t;
extern radar_recovery_profile_t * radar_recovery_profile;

#ifdef __cplusplus
}
#endif
#endif
