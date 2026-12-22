#include "glance.h"
#include "pomodoro.h"

static void add_slice(AppGlanceReloadSession *session, const char *subtitle,
                      time_t expiration_time) {
  const AppGlanceSlice slice = {
      .layout = {.icon = APP_GLANCE_SLICE_DEFAULT_ICON, .subtitle_template_string = subtitle},
      .expiration_time = expiration_time,
  };
  const AppGlanceResult result = app_glance_add_slice(session, slice);
  if (result != APP_GLANCE_RESULT_SUCCESS) {
    APP_LOG(APP_LOG_LEVEL_ERROR, "Adding glance slice failed: %d", result);
  }
}

// Once the cycle goes stale, opening the app shows work, so the launcher must say the same.
static void add_ready_slices(AppGlanceReloadSession *session, Phase phase, time_t ready_since) {
  const time_t stale_time = ready_since + STALE_CYCLE_SECONDS;
  if (phase != PhaseWork && stale_time > time(NULL)) {
    char subtitle[32];
    snprintf(subtitle, sizeof(subtitle), "%s ready", pomodoro_phase_name(phase));
    add_slice(session, subtitle, stale_time);
  }
  add_slice(session, "Work ready", APP_GLANCE_SLICE_NO_EXPIRATION);
}

static void reload_glance(AppGlanceReloadSession *session, size_t limit, void *context) {
  if (limit < 3) {
    APP_LOG(APP_LOG_LEVEL_ERROR, "Too few glance slices: %d", (int)limit);
    return;
  }

  char subtitle[80];
  switch (pomodoro_status()) {
    case StatusRunning: {
      const time_t end_time = pomodoro_end_time();
      snprintf(subtitle, sizeof(subtitle), "%s {time_until(%ld)|format('%%0M:%%0S')}",
               pomodoro_phase_name(pomodoro_phase()), (long)end_time);
      add_slice(session, subtitle, end_time);
      add_ready_slices(session, pomodoro_phase_after_completion(), end_time);
      break;
    }
    case StatusPaused: {
      const int remaining = pomodoro_remaining_seconds();
      snprintf(subtitle, sizeof(subtitle), "%s paused %02d:%02d",
               pomodoro_phase_name(pomodoro_phase()), remaining / SECONDS_PER_MINUTE,
               remaining % SECONDS_PER_MINUTE);
      add_slice(session, subtitle, APP_GLANCE_SLICE_NO_EXPIRATION);
      break;
    }
    case StatusReady:
      add_ready_slices(session, pomodoro_phase(), pomodoro_last_activity());
      break;
  }
}

void glance_update(void) { app_glance_reload(reload_glance, NULL); }
