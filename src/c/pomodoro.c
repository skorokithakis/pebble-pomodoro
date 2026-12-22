#include "pomodoro.h"

#define STATE_PERSIST_KEY 1
#define NO_WAKEUP (-1)
// The firmware rejects wakeups within 30 seconds of now.
#define EARLIEST_WAKEUP_SECONDS 31
// Each wakeup blocks a minute either side of itself, so later slots are tried a minute apart.
#define WAKEUP_ATTEMPTS 10

typedef struct {
  Phase phase;
  Status status;
  time_t end_time;
  int32_t paused_remaining_seconds;
  int32_t completed_in_cycle;
  int32_t today_count;
  int32_t today;
  time_t last_activity;
  WakeupId wakeup_id;
} State;

static State s_state = {.phase = PhaseWork, .status = StatusReady, .wakeup_id = NO_WAKEUP};

static void save(void) {
  const int written = persist_write_data(STATE_PERSIST_KEY, &s_state, sizeof(s_state));
  if (written != (int)sizeof(s_state)) {
    APP_LOG(APP_LOG_LEVEL_ERROR, "Saving state failed: %d", written);
  }
}

void pomodoro_load(void) {
  if (persist_exists(STATE_PERSIST_KEY)) {
    persist_read_data(STATE_PERSIST_KEY, &s_state, sizeof(s_state));
  }
}

static int32_t day_of(time_t timestamp) {
  const struct tm *local = localtime(&timestamp);
  return local->tm_year * 1000 + local->tm_yday;
}

static void cancel_wakeup(void) {
  if (s_state.wakeup_id >= 0) {
    wakeup_cancel(s_state.wakeup_id);
    s_state.wakeup_id = NO_WAKEUP;
  }
}

static void schedule_wakeup(void) {
  const time_t earliest = time(NULL) + EARLIEST_WAKEUP_SECONDS;
  const time_t wanted = s_state.end_time > earliest ? s_state.end_time : earliest;
  WakeupId id = E_RANGE;
  for (int attempt = 0; attempt < WAKEUP_ATTEMPTS && id == E_RANGE; attempt++) {
    id = wakeup_schedule(wanted + attempt * SECONDS_PER_MINUTE, 0, true);
  }
  if (id < 0) {
    APP_LOG(APP_LOG_LEVEL_ERROR, "Scheduling wakeup failed: %d", (int)id);
  }
  s_state.wakeup_id = id < 0 ? NO_WAKEUP : id;
}

static void run_for(int seconds) {
  cancel_wakeup();
  s_state.status = StatusRunning;
  s_state.end_time = time(NULL) + seconds;
  schedule_wakeup();
}

static void make_ready(Phase phase) {
  cancel_wakeup();
  s_state.phase = phase;
  s_state.status = StatusReady;
}

Phase pomodoro_phase(void) { return s_state.phase; }
Status pomodoro_status(void) { return s_state.status; }
int pomodoro_completed_in_cycle(void) { return s_state.completed_in_cycle; }
time_t pomodoro_end_time(void) { return s_state.end_time; }
time_t pomodoro_last_activity(void) { return s_state.last_activity; }

int pomodoro_today_count(void) {
  return s_state.today == day_of(time(NULL)) ? s_state.today_count : 0;
}

int pomodoro_phase_seconds(Phase phase) {
  switch (phase) {
    case PhaseShortBreak:
      return SHORT_BREAK_SECONDS;
    case PhaseLongBreak:
      return LONG_BREAK_SECONDS;
    default:
      return WORK_SECONDS;
  }
}

const char *pomodoro_phase_name(Phase phase) {
  switch (phase) {
    case PhaseShortBreak:
      return "Short break";
    case PhaseLongBreak:
      return "Long break";
    default:
      return "Work";
  }
}

int pomodoro_remaining_seconds(void) {
  switch (s_state.status) {
    case StatusRunning: {
      const int remaining = s_state.end_time - time(NULL);
      return remaining > 0 ? remaining : 0;
    }
    case StatusPaused:
      return s_state.paused_remaining_seconds;
    default:
      return pomodoro_phase_seconds(s_state.phase);
  }
}

Phase pomodoro_phase_after_completion(void) {
  if (s_state.phase != PhaseWork) {
    return PhaseWork;
  }
  return s_state.completed_in_cycle + 1 >= WORK_INTERVALS_PER_CYCLE ? PhaseLongBreak
                                                                    : PhaseShortBreak;
}

bool pomodoro_alert_time(time_t *alert_time) {
  return s_state.wakeup_id >= 0 && wakeup_query(s_state.wakeup_id, alert_time);
}

bool pomodoro_complete_if_elapsed(Phase *ended_phase) {
  if (s_state.status != StatusRunning || time(NULL) < s_state.end_time) {
    return false;
  }
  *ended_phase = s_state.phase;
  const Phase next_phase = pomodoro_phase_after_completion();
  if (s_state.phase == PhaseWork) {
    const int32_t day = day_of(s_state.end_time);
    if (s_state.today != day) {
      s_state.today = day;
      s_state.today_count = 0;
    }
    s_state.today_count++;
    s_state.completed_in_cycle++;
  } else if (s_state.phase == PhaseLongBreak) {
    s_state.completed_in_cycle = 0;
  }
  s_state.last_activity = s_state.end_time;
  make_ready(next_phase);
  save();
  return true;
}

void pomodoro_reset_stale_cycle(void) {
  if (s_state.status == StatusReady && time(NULL) - s_state.last_activity > STALE_CYCLE_SECONDS) {
    s_state.phase = PhaseWork;
    s_state.completed_in_cycle = 0;
    save();
  }
}

void pomodoro_toggle(void) {
  if (s_state.status == StatusRunning) {
    s_state.paused_remaining_seconds = pomodoro_remaining_seconds();
    cancel_wakeup();
    s_state.status = StatusPaused;
  } else {
    run_for(pomodoro_remaining_seconds());
  }
  s_state.last_activity = time(NULL);
  save();
}

void pomodoro_restart(void) {
  if (s_state.status == StatusRunning) {
    run_for(pomodoro_phase_seconds(s_state.phase));
  } else {
    make_ready(s_state.phase);
  }
  s_state.last_activity = time(NULL);
  save();
}

void pomodoro_skip(void) {
  if (s_state.phase == PhaseLongBreak) {
    s_state.completed_in_cycle = 0;
  }
  make_ready(s_state.phase == PhaseWork ? PhaseShortBreak : PhaseWork);
  s_state.last_activity = time(NULL);
  save();
}
