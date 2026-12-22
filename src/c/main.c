#include <pebble.h>

#include "glance.h"
#include "pomodoro.h"
#include "screen.h"

#define TAP_SLOP_PIXELS 20
#define TAP_MAX_MILLISECONDS 500

static Window *s_window;
static Layer *s_screen_layer;

static void vibrate_for_end_of(Phase phase) {
  static const uint32_t work_ended[] = {600, 200, 600, 200, 600};
  static const uint32_t break_ended[] = {150, 100, 150, 100, 150, 100, 150};
  const VibePattern pattern =
      phase == PhaseWork
          ? (VibePattern){.durations = work_ended, .num_segments = ARRAY_LENGTH(work_ended)}
          : (VibePattern){.durations = break_ended, .num_segments = ARRAY_LENGTH(break_ended)};
  vibes_enqueue_custom_pattern(pattern);
}

static void redraw(void) {
  // An interval can complete at launch, before the window exists.
  if (s_screen_layer) {
    layer_mark_dirty(s_screen_layer);
  }
}

static bool complete_interval_if_elapsed(void) {
  Phase ended_phase;
  if (!pomodoro_complete_if_elapsed(&ended_phase)) {
    return false;
  }
  vibrate_for_end_of(ended_phase);
  redraw();
  return true;
}

// A press that lands after the end but before the next tick must not act on the next phase.
static void perform(void (*action)(void)) {
  if (!complete_interval_if_elapsed()) {
    action();
    redraw();
  }
}

static void select_click_handler(ClickRecognizerRef recognizer, void *context) {
  perform(pomodoro_toggle);
}

static void up_click_handler(ClickRecognizerRef recognizer, void *context) {
  perform(pomodoro_restart);
}

static void down_click_handler(ClickRecognizerRef recognizer, void *context) {
  perform(pomodoro_skip);
}

static void click_config_provider(void *context) {
  window_single_click_subscribe(BUTTON_ID_SELECT, select_click_handler);
  window_single_click_subscribe(BUTTON_ID_UP, up_click_handler);
  window_single_click_subscribe(BUTTON_ID_DOWN, down_click_handler);
}

static uint64_t now_milliseconds(void) {
  time_t seconds;
  uint16_t milliseconds;
  time_ms(&seconds, &milliseconds);
  return (uint64_t)seconds * 1000 + milliseconds;
}

static void touch_handler(const TouchEvent *event, void *context) {
  static bool s_tap_possible;
  static GPoint s_touchdown;
  static uint64_t s_touchdown_milliseconds;

  if (event->type == TouchEvent_Touchdown) {
    // Non-navigational touches are brushes against a watch the user has not woken.
    s_tap_possible = !event->non_navigational;
    s_touchdown = GPoint(event->x, event->y);
    s_touchdown_milliseconds = now_milliseconds();
    return;
  }

  if (abs(event->x - s_touchdown.x) > TAP_SLOP_PIXELS ||
      abs(event->y - s_touchdown.y) > TAP_SLOP_PIXELS) {
    s_tap_possible = false;
  }
  if (event->type == TouchEvent_Liftoff && s_tap_possible) {
    s_tap_possible = false;
    // A palm resting on the screen stays put, so only its duration tells it from a tap.
    if (now_milliseconds() - s_touchdown_milliseconds <= TAP_MAX_MILLISECONDS) {
      perform(pomodoro_toggle);
    }
  }
}

static void tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  complete_interval_if_elapsed();
  redraw();
}

static void wakeup_handler(WakeupId wakeup_id, int32_t cookie) { complete_interval_if_elapsed(); }

static void window_load(Window *window) {
  Layer *root_layer = window_get_root_layer(window);
  s_screen_layer = screen_layer_create(layer_get_bounds(root_layer));
  layer_add_child(root_layer, s_screen_layer);
}

static void window_appear(Window *window) { touch_service_subscribe(touch_handler, NULL); }

static void window_disappear(Window *window) { touch_service_unsubscribe(); }

static void window_unload(Window *window) {
  layer_destroy(s_screen_layer);
  s_screen_layer = NULL;
}

static void init(void) {
  pomodoro_load();
  // Covers both a wakeup launch and an end that passed while the app was closed.
  complete_interval_if_elapsed();
  pomodoro_reset_stale_cycle();

  s_window = window_create();
  window_set_click_config_provider(s_window, click_config_provider);
  window_set_touch_bridge_disabled(s_window, true);
  window_set_window_handlers(s_window, (WindowHandlers){
                                           .load = window_load,
                                           .appear = window_appear,
                                           .disappear = window_disappear,
                                           .unload = window_unload,
                                       });
  window_stack_push(s_window, true);

  tick_timer_service_subscribe(SECOND_UNIT, tick_handler);
  wakeup_service_subscribe(wakeup_handler);
}

static void deinit(void) {
  glance_update();
  tick_timer_service_unsubscribe();
  window_destroy(s_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
