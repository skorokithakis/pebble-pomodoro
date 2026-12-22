#include "screen.h"
#include "pomodoro.h"

#define RING_THICKNESS 16
#define DOT_RADIUS 8
#define DOT_SPACING 28
#define DOTS_CENTER_Y 191

static void draw_centered_text(GContext *ctx, const char *text, const char *font_key, GRect bounds,
                               int top, int height, GColor color) {
  graphics_context_set_text_color(ctx, color);
  graphics_draw_text(ctx, text, fonts_get_system_font(font_key),
                     GRect(0, top, bounds.size.w, height), GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentCenter, NULL);
}

static void draw_ring(GContext *ctx, GRect bounds, GColor color) {
  graphics_context_set_fill_color(ctx, GColorLightGray);
  graphics_fill_radial(ctx, bounds, GOvalScaleModeFitCircle, RING_THICKNESS, 0, TRIG_MAX_ANGLE);
  const int32_t end_angle = TRIG_MAX_ANGLE * pomodoro_remaining_seconds() /
                            pomodoro_phase_seconds(pomodoro_phase());
  graphics_context_set_fill_color(ctx, color);
  graphics_fill_radial(ctx, bounds, GOvalScaleModeFitCircle, RING_THICKNESS, 0, end_angle);
}

static void draw_status(GContext *ctx, GRect bounds) {
  static char text[32];
  const Status status = pomodoro_status();
  if (status == StatusRunning) {
    time_t alert_time;
    if (!pomodoro_alert_time(&alert_time)) {
      snprintf(text, sizeof(text), "No alert if closed");
    } else if (alert_time != pomodoro_end_time()) {
      char clock[12];
      strftime(clock, sizeof(clock), clock_is_24h_style() ? "%H:%M" : "%I:%M",
               localtime(&alert_time));
      snprintf(text, sizeof(text), "Alert at %s", clock);
    } else {
      return;
    }
  } else {
    snprintf(text, sizeof(text), "%s", status == StatusPaused ? "PAUSED" : "READY");
  }
  draw_centered_text(ctx, text, FONT_KEY_GOTHIC_24_BOLD, bounds, 144, 28, GColorBlack);
}

static void draw_dots(GContext *ctx, GRect bounds, GColor color) {
  const int first_x = bounds.size.w / 2 - DOT_SPACING * (WORK_INTERVALS_PER_CYCLE - 1) / 2;
  graphics_context_set_fill_color(ctx, color);
  graphics_context_set_stroke_color(ctx, GColorBlack);
  graphics_context_set_stroke_width(ctx, 3);
  for (int index = 0; index < WORK_INTERVALS_PER_CYCLE; index++) {
    const GPoint center = GPoint(first_x + index * DOT_SPACING, DOTS_CENTER_Y);
    if (index < pomodoro_completed_in_cycle()) {
      graphics_fill_circle(ctx, center, DOT_RADIUS);
    } else {
      graphics_draw_circle(ctx, center, DOT_RADIUS - 1);
    }
  }
}

static void update_screen(Layer *layer, GContext *ctx) {
  const GRect bounds = layer_get_bounds(layer);
  const GColor color = pomodoro_phase() == PhaseWork ? GColorRed : GColorIslamicGreen;

  draw_ring(ctx, bounds, color);
  draw_centered_text(ctx, pomodoro_phase_name(pomodoro_phase()), FONT_KEY_GOTHIC_28_BOLD, bounds,
                     39, 34, color);

  static char time_text[16];
  const int remaining = pomodoro_remaining_seconds();
  snprintf(time_text, sizeof(time_text), "%02d:%02d", remaining / SECONDS_PER_MINUTE,
           remaining % SECONDS_PER_MINUTE);
  draw_centered_text(ctx, time_text, FONT_KEY_LECO_60_NUMBERS_AM_PM, bounds, 76, 66, GColorBlack);

  draw_status(ctx, bounds);
  draw_dots(ctx, bounds, color);

  static char today_text[16];
  snprintf(today_text, sizeof(today_text), "Today: %d", pomodoro_today_count());
  draw_centered_text(ctx, today_text, FONT_KEY_GOTHIC_24_BOLD, bounds, 202, 28, GColorBlack);
}

Layer *screen_layer_create(GRect bounds) {
  Layer *layer = layer_create(bounds);
  layer_set_update_proc(layer, update_screen);
  return layer;
}
