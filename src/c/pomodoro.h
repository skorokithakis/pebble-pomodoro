#pragma once

#include <pebble.h>

#define WORK_SECONDS (25 * SECONDS_PER_MINUTE)
#define SHORT_BREAK_SECONDS (5 * SECONDS_PER_MINUTE)
#define LONG_BREAK_SECONDS (15 * SECONDS_PER_MINUTE)
#define WORK_INTERVALS_PER_CYCLE 4
#define STALE_CYCLE_SECONDS (4 * SECONDS_PER_HOUR)

typedef enum { PhaseWork, PhaseShortBreak, PhaseLongBreak } Phase;
typedef enum { StatusReady, StatusRunning, StatusPaused } Status;

void pomodoro_load(void);

Phase pomodoro_phase(void);
Status pomodoro_status(void);
int pomodoro_completed_in_cycle(void);
int pomodoro_today_count(void);
int pomodoro_remaining_seconds(void);
time_t pomodoro_end_time(void);
time_t pomodoro_last_activity(void);
Phase pomodoro_phase_after_completion(void);
// Returns false when no wakeup will fire, so nothing alerts if the app is closed.
bool pomodoro_alert_time(time_t *alert_time);

int pomodoro_phase_seconds(Phase phase);
const char *pomodoro_phase_name(Phase phase);

// The only path that completes an interval; safe to call at any time.
bool pomodoro_complete_if_elapsed(Phase *ended_phase);
void pomodoro_reset_stale_cycle(void);
void pomodoro_toggle(void);
void pomodoro_restart(void);
void pomodoro_skip(void);
