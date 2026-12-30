#include <pebble.h>
#include "lcars_theme.h"
#include "clock_format.h"
#include "alarm_peek.h"
#include "palette_ink.h"
#include "stardate.h"
#include "sun_peek.h"
#include "look_watch.h"
#include "look_gate.h"

static Window *s_window;
static Layer *s_canvas;

static GBitmap *s_background;

static GFont s_font_time;
static GFont s_font_date;
static GFont s_font_value;
static GFont s_font_batt;

static GBitmap *s_icon_cond;   // points at whichever weather icon is current
static GBitmap *s_icon_clear;
static GBitmap *s_icon_clear_n;
static GBitmap *s_icon_partly;
static GBitmap *s_icon_partly_n;
static GBitmap *s_icon_cloud;
static GBitmap *s_icon_fog;
static GBitmap *s_icon_rain;
static GBitmap *s_icon_snow;
static GBitmap *s_icon_storm;

static char s_time_text[8];
static char s_ampm_text[4];    // empty in 24-hour mode, which is what selects
                               // the centring path in canvas_update_proc()
static char s_date_text[12];
static char s_batt_text[8];
static char s_cond_text[10];
static char s_temp_text[12];
static char s_hr_text[8];
static char s_steps_text[8];

static int s_cond_code = COND_UNKNOWN;
static bool s_is_day = true;
static bool s_connected;

// Settings, mirrored from the Clay panel and persisted so they survive a
// reload without waiting on the phone.
static int  s_date_format = DATE_STARDATE;
static bool s_temp_fahrenheit = false;
static int  s_vibe_bt = VIBE_SHORT;
static bool s_vibe_hourly = false;
static bool s_dark = false;
static int  s_palette = PAL_TNG;
static bool s_flick_enabled = true;
static bool s_sun_peek_enabled = true;
// Today's sunrise and sunset, then tomorrow's. 0 means the event does not
// exist — polar day or night, not a transport failure.
static int32_t s_sun[SUN_EVENTS];
static char s_sun_rise[8];
static char s_sun_set[8];
static bool s_sun_showing;
// Look to Light: turns the backlight on when the wearer looks at the watch,
// rather than when they shake it. Off by default, because it is the one
// setting here that costs real battery — see apply_look_setting().
static bool s_look_enabled;
static int  s_look_gate = LOOK_GATE_STEADY;
static LookGateState s_gate;

// Peek state. s_peek_digits is empty when the date is showing normally, which
// is what selects the peek path in the draw code.
static char s_peek_digits[8];
static char s_peek_suffix[4];
static AppTimer *s_peek_timer;
static uint64_t s_last_tap_ms;

// Persisted so the last weather reading survives a watchface reload rather
// than blanking out until the phone answers again.
#define PKEY_COND        1
#define PKEY_TEMP        2
#define PKEY_DAY         3
#define PKEY_DATE_FORMAT 4
#define PKEY_TEMP_UNIT   5
#define PKEY_VIBE_BT     6
#define PKEY_VIBE_HOURLY 7
#define PKEY_DARK_MODE   8
#define PKEY_ALARM_PEEK  9
#define PKEY_PALETTE    10
#define PKEY_SUN_PEEK   11
#define PKEY_SUN_TIMES  12
#define PKEY_LOOK_LIGHT 13
#define PKEY_LOOK_GATE  14

// Defined down with the rest of the resource lifecycle, but called from
// inbox_received() well above it.
static void apply_theme(void);

static GBitmap *load_icon(uint32_t light_id, uint32_t dark_id) {
  return gbitmap_create_with_resource(s_dark ? dark_id : light_id);
}

static GColor ground_colour(void) {
  return s_dark ? C_GROUND_DARK : C_GROUND_LIGHT;
}

static GColor text_on_ground(void) {
  return s_dark ? C_TEXT_DARK : C_TEXT_LIGHT;
}

// Measured per variant at build time; see palette_ink.h.
static PaletteInk current_ink(void) {
  return s_palette_ink[s_palette][s_dark ? 1 : 0];
}

// A custom font that fails to load would otherwise be passed to
// graphics_draw_text as NULL. Falling back to a system font keeps the face
// readable instead of betting on how the renderer handles it.
static GFont load_font(uint32_t resource_id, const char *fallback_key) {
  GFont f = fonts_load_custom_font(resource_get_handle(resource_id));
  return f ? f : fonts_get_system_font(fallback_key);
}

// The phone is not a trusted source of well-formed values. Unclamped, a
// six-digit temperature truncates mid-way through the two-byte degree sign and
// leaves invalid UTF-8, which the renderer drops silently — the field just goes
// blank. Clamping keeps the buffer whole for anything that can be printed.
// Bounds are what actually renders, not what int32 allows. Measured on the
// watch: "100°C" is 48px of the 49px field but "999°C" overflows, because 1 is
// a narrow glyph in Antonio and 9 is not. 199 is past any real temperature in
// either unit and still leads with the narrow digit.
static void set_temp_text(int degrees) {
  if (degrees > 199) degrees = 199;
  if (degrees < -99) degrees = -99;
  snprintf(s_temp_text, sizeof(s_temp_text), "%d°%c", degrees,
           s_temp_fahrenheit ? 'F' : 'C');
}

// Antonio sits low in its line box, so every field is nudged up a little.
static void draw_text(GContext *ctx, const char *text, GFont font,
                      int x, int y, int w, int h, GTextAlignment align) {
  graphics_draw_text(ctx, text, font, GRect(x, y - 3, w, h + 6),
                     GTextOverflowModeTrailingEllipsis, align, NULL);
}

// In 24-hour mode the clock is simply centred in the content column. In 12-hour
// mode the digits and the AM/PM suffix are measured and centred as one block,
// so the pair stays put as the digits change width — "1:11 AM" and "12:59 PM"
// differ by some 20px, and a fixed suffix column would shove the clock sideways
// every time the hour rolled over.
static void draw_clock(GContext *ctx) {
  if (s_ampm_text[0] == '\0') {
    draw_text(ctx, s_time_text, s_font_time, CONT_X, TIME_Y, CONT_W, TIME_H,
              GTextAlignmentCenter);
    return;
  }

  GSize digits = graphics_text_layout_get_content_size(
      s_time_text, s_font_time, GRect(0, 0, CONT_W, TIME_H + 6),
      GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  GSize suffix = graphics_text_layout_get_content_size(
      s_ampm_text, s_font_batt, GRect(0, 0, AMPM_W, AMPM_H + 6),
      GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);

  int total = digits.w + AMPM_GAP + suffix.w;
  int x = CONT_X + (CONT_W - total) / 2;
  if (x < CONT_X) x = CONT_X;   // never start left of the column

  draw_text(ctx, s_time_text, s_font_time, x, TIME_Y, digits.w, TIME_H,
            GTextAlignmentLeft);
  draw_text(ctx, s_ampm_text, s_font_batt, x + digits.w + AMPM_GAP, AMPM_Y,
            AMPM_W, AMPM_H, GTextAlignmentLeft);
}

// While the peek is up, the date field carries the alarm and the STARDATE
// caption is covered over. The caption is part of the artwork, so this paints
// the ground colour across exactly the measured 64x12 the word occupies — any
// wider and it would eat into the orange block at x62 or the red bar at x127.
//
// The time is formatted the same way the clock is, through clock_format_12h(),
// so the peek follows the watch's 12/24-hour setting instead of inventing its
// own.
// Takes over the SENSORS / VITALS row for the peek's five seconds. Both labels
// are painted into the artwork, so they have to be overpainted — the same move
// draw_peek() makes on STARDATE.
static void draw_sun_peek(GContext *ctx) {
  graphics_context_set_fill_color(ctx, ground_colour());
  graphics_fill_rect(ctx, GRect(SUN_L1_X, SUN_LABEL_Y, SUN_L1_W, SUN_LABEL_H),
                     0, GCornerNone);
  graphics_fill_rect(ctx, GRect(SUN_L2_X, SUN_LABEL_Y, SUN_L2_W, SUN_LABEL_H),
                     0, GCornerNone);
  // Clears the painted heart along with the values. The weather icon needs no
  // clearing: it is drawn by us, and we simply do not draw it while peeking.
  graphics_fill_rect(ctx, GRect(CONT_X, SUN_BAND_Y, CONT_W, SUN_BAND_H),
                     0, GCornerNone);

  graphics_context_set_text_color(ctx, text_on_ground());
  draw_text(ctx, "RISE", s_font_batt, SUN_L1_X, SUN_LABEL_Y,
            SUN_L1_W, SUN_LABEL_H, GTextAlignmentCenter);
  draw_text(ctx, "SET", s_font_batt, SUN_L2_X, SUN_LABEL_Y,
            SUN_L2_W, SUN_LABEL_H, GTextAlignmentCenter);
  draw_text(ctx, s_sun_rise, s_font_value, SUN_V1_X, SUN_VAL_Y,
            SUN_V1_W, SUN_VAL_H, GTextAlignmentCenter);
  draw_text(ctx, s_sun_set, s_font_value, SUN_V2_X, SUN_VAL_Y,
            SUN_V2_W, SUN_VAL_H, GTextAlignmentCenter);
}

static void draw_peek(GContext *ctx) {
  graphics_context_set_fill_color(ctx, ground_colour());
  graphics_fill_rect(ctx, GRect(LABEL_X, LABEL_Y, LABEL_W, LABEL_H), 0, GCornerNone);

  graphics_context_set_text_color(ctx, text_on_ground());
  draw_text(ctx, "NEXT ALM", s_font_batt, LABEL_X, LABEL_Y, LABEL_W, LABEL_H,
            GTextAlignmentCenter);

  if (s_peek_suffix[0] == '\0') {
    draw_text(ctx, s_peek_digits, s_font_date, CONT_X, DATE_Y, CONT_W, DATE_H,
              GTextAlignmentCenter);
    return;
  }

  // Same combined centring as draw_clock(): measure both and centre the pair,
  // so the block does not shuffle sideways as the digits change width.
  GSize digits = graphics_text_layout_get_content_size(
      s_peek_digits, s_font_date, GRect(0, 0, CONT_W, DATE_H + 6),
      GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  GSize suffix = graphics_text_layout_get_content_size(
      s_peek_suffix, s_font_batt, GRect(0, 0, AMPM_W, AMPM_H + 6),
      GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);

  int total = digits.w + AMPM_GAP + suffix.w;
  int x = CONT_X + (CONT_W - total) / 2;
  if (x < CONT_X) x = CONT_X;

  draw_text(ctx, s_peek_digits, s_font_date, x, DATE_Y, digits.w, DATE_H,
            GTextAlignmentLeft);
  draw_text(ctx, s_peek_suffix, s_font_batt, x + digits.w + AMPM_GAP,
            DATE_Y + DATE_H - AMPM_H - 2, AMPM_W, AMPM_H, GTextAlignmentLeft);
}

static void canvas_update_proc(Layer *layer, GContext *ctx) {
  // Verified: passing a NULL bitmap here takes the watchface down. The
  // background is the largest allocation on the heap, so it is the one most
  // likely to fail under pressure — fall back to a blank ground and keep the
  // values readable rather than crashing.
  if (s_background) {
    graphics_context_set_compositing_mode(ctx, GCompOpAssign);
    graphics_draw_bitmap_in_rect(ctx, s_background, GRect(0, 0, SCREEN_W, SCREEN_H));
  } else {
    graphics_context_set_fill_color(ctx, ground_colour());
    graphics_fill_rect(ctx, GRect(0, 0, SCREEN_W, SCREEN_H), 0, GCornerNone);
  }

  graphics_context_set_text_color(ctx, text_on_ground());

  draw_clock(ctx);
  if (s_peek_digits[0] != '\0') {
    draw_peek(ctx);
  } else {
    draw_text(ctx, s_date_text, s_font_date, CONT_X, DATE_Y, CONT_W, DATE_H,
              GTextAlignmentCenter);
  }
  // Both sit on LCARS blocks that keep their colour in both themes, so neither
  // follows the ground — but they sit on opposite ends of the rail's range and
  // need opposite inks.
  PaletteInk ink = current_ink();
  graphics_context_set_text_color(ctx, ink.battery);
  draw_text(ctx, s_batt_text, s_font_batt, BATT_X, BATT_Y, BATT_W, BATT_H,
            GTextAlignmentCenter);
  if (s_connected) {
    graphics_context_set_text_color(ctx, ink.link);
    draw_text(ctx, "LINK", s_font_batt, LINK_X, LINK_Y, LINK_W, LINK_H,
              GTextAlignmentCenter);
  }
  // No event service exists for Quiet Time, so this is read at draw time. The
  // minute tick already redraws, and Quiet Time only ever turns over on a
  // minute boundary, so nothing finer is needed.
  if (quiet_time_is_active()) {
    graphics_context_set_text_color(ctx, ink.quiet);
    draw_text(ctx, "QUIET", s_font_batt, QT_X, QT_Y, QT_W, QT_H,
              GTextAlignmentCenter);
  }
  graphics_context_set_text_color(ctx, text_on_ground());

  if (s_sun_showing) {
    draw_sun_peek(ctx);
  } else {
    if (s_icon_cond) {
      graphics_context_set_compositing_mode(ctx, GCompOpSet);
      graphics_draw_bitmap_in_rect(
          ctx, s_icon_cond, GRect(COND_ICON_X, COND_ICON_Y, ICON_SZ, ICON_SZ));
    }

    draw_text(ctx, s_cond_text, s_font_value, COND_TEXT_X, COND_TEXT_Y,
              COND_TEXT_W, COND_TEXT_H, GTextAlignmentLeft);
    draw_text(ctx, s_hr_text, s_font_value, HR_TEXT_X, HR_TEXT_Y,
              HR_TEXT_W, HR_TEXT_H, GTextAlignmentLeft);
  }
  draw_text(ctx, s_temp_text, s_font_value, TEMP_TEXT_X, TEMP_TEXT_Y,
            TEMP_TEXT_W, TEMP_TEXT_H, GTextAlignmentLeft);
  draw_text(ctx, s_steps_text, s_font_value, STEPS_TEXT_X, STEPS_TEXT_Y,
            STEPS_TEXT_W, STEPS_TEXT_H, GTextAlignmentLeft);
}

// ---------------------------------------------------------------------------
// Data
// ---------------------------------------------------------------------------

// Abbreviations are chosen by measured width, not letter count: the readout
// column is 49px at Antonio 22, and W is far wider than the average cap, so
// SHWRS (53px) and SNSHW (54px) overflowed while five-letter CLEAR (46px) is
// fine. tools/measure_text.py checks a candidate before it ships.
//
// The icon is the at-a-glance cue; the text is what actually distinguishes
// drizzle from freezing rain.
static void apply_condition(int code) {
  s_cond_code = code;
  switch (code) {
    case COND_CLEAR:
      s_icon_cond = s_is_day ? s_icon_clear : s_icon_clear_n;
      strcpy(s_cond_text, "CLEAR"); break;
    case COND_PARTLY:
      s_icon_cond = s_is_day ? s_icon_partly : s_icon_partly_n;
      strcpy(s_cond_text, "PTCLD"); break;
    case COND_CLOUD:
      s_icon_cond = s_icon_cloud; strcpy(s_cond_text, "CLDY"); break;
    case COND_FOG:
      s_icon_cond = s_icon_fog;   strcpy(s_cond_text, "FOG");   break;
    case COND_DRIZZLE:
      s_icon_cond = s_icon_rain;  strcpy(s_cond_text, "DRIZL"); break;
    case COND_RAIN:
      s_icon_cond = s_icon_rain;  strcpy(s_cond_text, "RAIN");  break;
    case COND_FZRAIN:
      s_icon_cond = s_icon_rain;  strcpy(s_cond_text, "FZRN");  break;
    case COND_SNOW:
      s_icon_cond = s_icon_snow;  strcpy(s_cond_text, "SNOW");  break;
    case COND_SHOWERS:
      s_icon_cond = s_icon_rain;  strcpy(s_cond_text, "SHWR"); break;
    case COND_SNOWSH:
      s_icon_cond = s_icon_snow;  strcpy(s_cond_text, "SNSH"); break;
    case COND_STORM:
      s_icon_cond = s_icon_storm; strcpy(s_cond_text, "STRM"); break;
    // "?" is something to wait out, "!" is something to go and fix. Keeping
    // the two apart is the whole point: a refusal never resolves itself.
    case COND_NO_LOCATION:
      s_icon_cond = NULL;         strcpy(s_cond_text, "GPS?");  break;
    case COND_NO_NET:
      s_icon_cond = NULL;         strcpy(s_cond_text, "NET?");  break;
    case COND_LOC_DENIED:
      s_icon_cond = NULL;         strcpy(s_cond_text, "LOC!");  break;
    case COND_NET_DENIED:
      s_icon_cond = NULL;         strcpy(s_cond_text, "NET!");  break;
    default:
      s_icon_cond = NULL;         strcpy(s_cond_text, "--");    break;
  }
}

// Follows the watch's own 12/24-hour setting. There is deliberately no override
// in the settings panel: it would be a second switch for the same choice, and
// the two could disagree.
static void update_time(struct tm *t) {
  if (clock_is_24h_style()) {
    strftime(s_time_text, sizeof(s_time_text), "%H:%M", t);
    s_ampm_text[0] = '\0';
  } else {
    clock_format_12h(t->tm_hour, t->tm_min,
                     s_time_text, sizeof(s_time_text),
                     s_ampm_text, sizeof(s_ampm_text));
  }

  if (s_date_format == DATE_STARDATE) {
    // The banner says STARDATE; this is the one format that makes that true.
    stardate_format(t->tm_year + 1900, t->tm_yday, t->tm_hour, t->tm_min,
                    s_date_text, sizeof(s_date_text));
  } else {
    const char *fmt = "%d.%m.%Y";
    if (s_date_format == DATE_MDY) fmt = "%m.%d.%Y";
    else if (s_date_format == DATE_ISO) fmt = "%Y-%m-%d";
    strftime(s_date_text, sizeof(s_date_text), fmt, t);
  }
}

// ---------------------------------------------------------------------------
// Alarm peek
// ---------------------------------------------------------------------------

static void end_peek(void *unused) {
  s_peek_timer = NULL;
  s_peek_digits[0] = '\0';
  s_peek_suffix[0] = '\0';
  s_sun_showing = false;
  if (s_canvas) layer_mark_dirty(s_canvas);
}

// Formats one event into buf. In 12-hour mode the AM/PM suffix is dropped:
// the labels above already say which is which, and neither field has room for
// it. A sunrise at 7:34 is not going to be mistaken for the evening.
static void format_sun(int32_t at, char *buf, size_t n) {
  if (at == 0) { strncpy(buf, "--:--", n); buf[n - 1] = '\0'; return; }
  time_t when = (time_t)at;
  struct tm *t = localtime(&when);
  if (clock_is_24h_style()) {
    strftime(buf, n, "%H:%M", t);
  } else {
    char suffix[4];
    clock_format_12h(t->tm_hour, t->tm_min, buf, n, suffix, sizeof(suffix));
  }
}

// The two shown are not simply today's pair: after today's sunset the next
// sunrise is tomorrow's, so the row would otherwise read a time that has gone.
static void fill_sun_text(void) {
  int rise, set;
  sun_pair((int32_t)time(NULL), s_sun, &rise, &set);
  // -1, or a slot holding 0, both mean there is nothing to show: no data has
  // arrived yet, or the sun does not rise or set here at all this week.
  format_sun(rise >= 0 ? s_sun[rise] : 0, s_sun_rise, sizeof(s_sun_rise));
  format_sun(set  >= 0 ? s_sun[set]  : 0, s_sun_set,  sizeof(s_sun_set));
}

static void start_peek(void) {
  time_t when;
  if (alarm_service_peek_next(&when)) {
    struct tm *t = localtime(&when);
    if (clock_is_24h_style()) {
      strftime(s_peek_digits, sizeof(s_peek_digits), "%H:%M", t);
      s_peek_suffix[0] = '\0';
    } else {
      clock_format_12h(t->tm_hour, t->tm_min,
                       s_peek_digits, sizeof(s_peek_digits),
                       s_peek_suffix, sizeof(s_peek_suffix));
    }
  } else {
    strcpy(s_peek_digits, "--:--");
    s_peek_suffix[0] = '\0';
  }

  // Each half of the peek is independent, so turning the alarm off still
  // leaves the sun row on the same flick.
  if (!s_flick_enabled) { s_peek_digits[0] = '\0'; s_peek_suffix[0] = '\0'; }
  if (s_sun_peek_enabled) { fill_sun_text(); s_sun_showing = true; }

  // Tapping again while it is up restarts the five seconds rather than
  // stacking a second timer on top of the first.
  if (s_peek_timer) app_timer_cancel(s_peek_timer);
  s_peek_timer = app_timer_register(ALARM_PEEK_MS, end_peek, NULL);

  if (s_canvas) layer_mark_dirty(s_canvas);
}

// The accelerometer, not the touchscreen. Pebble's Touch guide is explicit:
// "Touch input is currently not supported in watchfaces ... touch is
// intentionally restricted to watchapps." Confirmed on the watch: subscribing
// succeeded, the availability check returned true, and not one event ever
// arrived. The SDK header misleads here — it documents non_navigational as
// "unarmed contact on the idle watchface", as though watchfaces got touches.
//
// The gesture is two quick flicks of the wrist. The tap detector does not
// distinguish a flick from a knock on the case, and a flick turns out to be far
// the easier of the two to perform — a knock has to be hard before the
// firmware's fixed threshold notices it, and the SDK exposes no way to lower it.
//
// Any axis counts. A flick is mostly x and y; filtering would mean choosing
// between the two gestures, and the flick is the one being asked for.
static void tap_handler(AccelAxisType axis, int32_t direction) {

  time_t s; uint16_t ms;
  time_ms(&s, &ms);
  uint64_t now = (uint64_t)s * 1000 + ms;

  if (alarm_peek_is_double_tap(now, &s_last_tap_ms)) start_peek();
}

// Only hold the tap service while the feature is on. There is no availability
// check to make: every Pebble has an accelerometer, unlike the touchscreen.
// The accelerometer stream Look to Light needs. By the library's own
// measurement this is 2.6 wake-ups a second, against the one a minute the
// watchface otherwise lives on — so it exists only while the setting is on,
// and the setting starts off.
//
// Verified that this coexists with accel_tap_service, which the wrist-flick
// peek uses: with both subscribed, three emulated taps arrived alongside 196
// samples. The SDK header does not say they can, only that accel_service_peek()
// cannot be used while data events are subscribed — and we never peek.
static void look_accel_handler(AccelData *data, uint32_t num) {
  for (uint32_t i = 0; i < num; i++) {
    // Samples taken while the watch buzzes say nothing about the arm, and this
    // face buzzes: on disconnect and on the hour.
    if (look_shaken(&data[i])) continue;
    bool started = look_feed(data[i].x, data[i].y, data[i].z) == LOOK_STARTED;
    // Every sample goes through the gate, not just the reported one: it waits
    // for the pose to settle, so the samples after the report are the point.
    if (look_gate_feed(&s_gate, s_look_gate, started, data[i].x, data[i].y))
      look_light();
  }
  look_pace();
}

static void apply_look_setting(void) {
  static bool subscribed = false;
  if (s_look_enabled && !subscribed) {
    s_gate = (LookGateState){ 0 };
    look_subscribe(look_accel_handler);
    subscribed = true;
  } else if (!s_look_enabled && subscribed) {
    accel_data_service_unsubscribe();
    subscribed = false;
  }
}

static void apply_alarm_peek_setting(void) {
  static bool subscribed = false;
  // One gesture serves both halves, so the tap service is wanted as long as
  // either is on.
  bool wanted = s_flick_enabled || s_sun_peek_enabled;

  if (wanted && !subscribed) {
    accel_tap_service_subscribe(tap_handler);
    subscribed = true;
  } else if (!wanted && subscribed) {
    accel_tap_service_unsubscribe();
    subscribed = false;
    if (s_peek_timer) { app_timer_cancel(s_peek_timer); s_peek_timer = NULL; }
    end_peek(NULL);
  }
}

static void update_health(void) {
#if defined(PBL_HEALTH)
  HealthServiceAccessibilityMask steps_ok =
      health_service_metric_accessible(HealthMetricStepCount,
                                       time_start_of_today(), time(NULL));
  if (steps_ok & HealthServiceAccessibilityMaskAvailable) {
    snprintf(s_steps_text, sizeof(s_steps_text), "%d",
             (int)health_service_sum_today(HealthMetricStepCount));
  } else if (steps_ok & HealthServiceAccessibilityMaskNoPermission) {
    strcpy(s_steps_text, "PERM");
  } else {
    strcpy(s_steps_text, "--");
  }

  // Heart rate used to be peeked blind, so a refused permission looked exactly
  // like a watch that had not taken a reading yet. Ask first, and say which.
  HealthServiceAccessibilityMask hr_ok =
      health_service_metric_accessible(HealthMetricHeartRateBPM,
                                       time(NULL) - 60, time(NULL));
  if (hr_ok & HealthServiceAccessibilityMaskNoPermission) {
    strcpy(s_hr_text, "PERM");
  } else if (!(hr_ok & HealthServiceAccessibilityMaskAvailable)) {
    strcpy(s_hr_text, "--");
  } else {
    HealthValue hr = health_service_peek_current_value(HealthMetricHeartRateBPM);
    if (hr > 0 && hr < 300) {
      snprintf(s_hr_text, sizeof(s_hr_text), "%d", (int)hr);
    } else {
      strcpy(s_hr_text, "--");
    }
  }
#else
  strcpy(s_steps_text, "--");
  strcpy(s_hr_text, "--");
#endif
}

// One place that decides whether the watch is allowed to buzz, so both the
// connection alert and the hourly chime inherit the Quiet Time rule the SDK
// asks watchfaces to honour.
//
// 150ms rather than the 60ms first shipped. The Time 2 uses a linear resonant
// actuator, which reaches amplitude far faster than a rotating-mass motor, so
// a pulse that short is not impossible in principle — but it leaves only a few
// tens of ms at full amplitude, which is easy to miss on a loose strap. The
// panel exposes a longer option rather than guessing a single right answer.
static void buzz(int strength) {
  if (strength == VIBE_OFF || quiet_time_is_active()) return;

  if (strength == VIBE_LONG) {
    vibes_short_pulse();     // the OS's own calibrated short buzz
    return;
  }
  static const uint32_t pulse[] = { 150 };
  VibePattern pat = { .durations = pulse, .num_segments = ARRAY_LENGTH(pulse) };
  vibes_enqueue_custom_pattern(pat);
}

static void update_connection(bool connected) {
  bool was_connected = s_connected;
  s_connected = connected;

  // Only on the way down, and never for the initial state — s_connected is
  // seeded in init() before subscribing, so loading the watchface while the
  // phone is already out of range stays silent.
  if (was_connected && !connected) {
    buzz(s_vibe_bt);
  }

  if (s_canvas) layer_mark_dirty(s_canvas);
}

static void update_battery(BatteryChargeState state) {
  snprintf(s_batt_text, sizeof(s_batt_text), "%d%%", state.charge_percent);
  if (s_canvas) layer_mark_dirty(s_canvas);
}

static void tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  update_time(tick_time);
  update_health();

  // MINUTE_UNIT is already subscribed for the clock, so the hourly chime is
  // just a check rather than a second subscription.
  if (s_vibe_hourly && tick_time->tm_min == 0) {
    buzz(VIBE_SHORT);
  }

  if (s_canvas) layer_mark_dirty(s_canvas);
}

static void health_handler(HealthEventType event, void *context) {
  update_health();
  if (s_canvas) layer_mark_dirty(s_canvas);
}

static void inbox_received(DictionaryIterator *iter, void *context) {
  Tuple *cond = dict_find(iter, MESSAGE_KEY_CONDITION);
  Tuple *temp = dict_find(iter, MESSAGE_KEY_TEMPERATURE);
  Tuple *day  = dict_find(iter, MESSAGE_KEY_IS_DAY);

  // Settings. Clay sends these as strings for selects and a byte for toggles,
  // so accept whichever arrives rather than assuming one shape.
  Tuple *t;
  if ((t = dict_find(iter, MESSAGE_KEY_DATE_FORMAT))) {
    s_date_format = (t->type == TUPLE_CSTRING) ? atoi(t->value->cstring)
                                               : (int)t->value->int32;
    persist_write_int(PKEY_DATE_FORMAT, s_date_format);
  }
  if ((t = dict_find(iter, MESSAGE_KEY_TEMP_UNIT))) {
    int unit = (t->type == TUPLE_CSTRING) ? atoi(t->value->cstring)
                                          : (int)t->value->int32;
    s_temp_fahrenheit = (unit != 0);
    persist_write_bool(PKEY_TEMP_UNIT, s_temp_fahrenheit);
  }
  if ((t = dict_find(iter, MESSAGE_KEY_VIBE_BT))) {
    s_vibe_bt = (t->type == TUPLE_CSTRING) ? atoi(t->value->cstring)
                                           : (int)t->value->int32;
    persist_write_int(PKEY_VIBE_BT, s_vibe_bt);
  }
  if ((t = dict_find(iter, MESSAGE_KEY_VIBE_HOURLY))) {
    s_vibe_hourly = t->value->int32 != 0;
    persist_write_bool(PKEY_VIBE_HOURLY, s_vibe_hourly);
  }
  if ((t = dict_find(iter, MESSAGE_KEY_ALARM_PEEK))) {
    bool on = (t->type == TUPLE_CSTRING) ? (atoi(t->value->cstring) != 0)
                                         : (t->value->int32 != 0);
    if (on != s_flick_enabled) {
      s_flick_enabled = on;
      persist_write_bool(PKEY_ALARM_PEEK, s_flick_enabled);
      apply_alarm_peek_setting();
    }
  }

  if ((t = dict_find(iter, MESSAGE_KEY_LOOK_SENS))) {
    int v = (t->type == TUPLE_CSTRING) ? atoi(t->value->cstring) : t->value->int32;
    if (v >= 0 && v <= LOOK_GATE_FIRM && v != s_look_gate) {
      s_look_gate = v;
      s_gate = (LookGateState){ 0 };   // a half-counted look means nothing now
      persist_write_int(PKEY_LOOK_GATE, s_look_gate);
    }
  }

  if ((t = dict_find(iter, MESSAGE_KEY_LOOK_LIGHT))) {
    bool on = (t->type == TUPLE_CSTRING) ? (atoi(t->value->cstring) != 0)
                                         : (t->value->int32 != 0);
    if (on != s_look_enabled) {
      s_look_enabled = on;
      persist_write_bool(PKEY_LOOK_LIGHT, s_look_enabled);
      apply_look_setting();
    }
  }

  if ((t = dict_find(iter, MESSAGE_KEY_SUN_PEEK))) {
    bool on = (t->type == TUPLE_CSTRING) ? (atoi(t->value->cstring) != 0)
                                         : (t->value->int32 != 0);
    if (on != s_sun_peek_enabled) {
      s_sun_peek_enabled = on;
      persist_write_bool(PKEY_SUN_PEEK, s_sun_peek_enabled);
      apply_alarm_peek_setting();
    }
  }

  // The four arrive together on every weather fetch, so they are taken as a
  // set: a partial update would leave today's pair beside tomorrow's stale one.
  {
    Tuple *r0 = dict_find(iter, MESSAGE_KEY_SUN_R0);
    Tuple *s0 = dict_find(iter, MESSAGE_KEY_SUN_S0);
    Tuple *r1 = dict_find(iter, MESSAGE_KEY_SUN_R1);
    Tuple *s1 = dict_find(iter, MESSAGE_KEY_SUN_S1);
    if (r0 && s0 && r1 && s1) {
      s_sun[0] = r0->value->int32;
      s_sun[1] = s0->value->int32;
      s_sun[2] = r1->value->int32;
      s_sun[3] = s1->value->int32;
      persist_write_data(PKEY_SUN_TIMES, s_sun, sizeof(s_sun));
    }
  }
  if ((t = dict_find(iter, MESSAGE_KEY_PALETTE))) {
    int pal = (t->type == TUPLE_CSTRING) ? atoi(t->value->cstring)
                                         : (int)t->value->int32;
    if (pal >= 0 && pal < PAL_COUNT && pal != s_palette) {
      s_palette = pal;
      persist_write_int(PKEY_PALETTE, s_palette);
      apply_theme();
    }
  }
  if ((t = dict_find(iter, MESSAGE_KEY_DARK_MODE))) {
    bool dark = (t->type == TUPLE_CSTRING) ? (atoi(t->value->cstring) != 0)
                                           : (t->value->int32 != 0);
    // Only on a real change. Clay resends every setting each time the panel is
    // saved, so without this the whole bitmap set would be freed and reloaded
    // on every save, for nothing.
    if (dark != s_dark) {
      s_dark = dark;
      persist_write_bool(PKEY_DARK_MODE, s_dark);
      apply_theme();
    }
  }

  // Read the day flag first so apply_condition() picks the right variant.
  if (day) {
    s_is_day = day->value->int32 != 0;
    persist_write_bool(PKEY_DAY, s_is_day);
  }
  if (cond) {
    int code = (int)cond->value->int32;
    apply_condition(code);
    // Only remember real readings — a failure state should not come back after
    // a reload and masquerade as the current weather.
    if (code >= COND_CLEAR && code <= COND_LAST_REAL) {
      persist_write_int(PKEY_COND, code);
    }
  }
  if (temp) {
    set_temp_text((int)temp->value->int32);
    persist_write_int(PKEY_TEMP, (int)temp->value->int32);
  }

  // The date only redraws on a tick otherwise, so a format change would sit
  // unseen for up to a minute.
  time_t now = time(NULL);
  update_time(localtime(&now));

  if (s_canvas) layer_mark_dirty(s_canvas);
}

// ---------------------------------------------------------------------------

// Only the active theme's bitmaps are held, so the heap cost is the same as it
// was with one theme: a single background plus one icon set.
static void load_theme_bitmaps(void) {
  // Palette x theme. Ordered to match the Palette enum.
  static const uint32_t backgrounds[PAL_COUNT][2] = {
    { RESOURCE_ID_BACKGROUND_TNG,   RESOURCE_ID_BACKGROUND_TNG_DARK   },
    { RESOURCE_ID_BACKGROUND_BLUE,  RESOURCE_ID_BACKGROUND_BLUE_DARK  },
    { RESOURCE_ID_BACKGROUND_OCHRE, RESOURCE_ID_BACKGROUND_OCHRE_DARK },
    { RESOURCE_ID_BACKGROUND_ALERT, RESOURCE_ID_BACKGROUND_ALERT_DARK },
    { RESOURCE_ID_BACKGROUND_MONO,  RESOURCE_ID_BACKGROUND_MONO_DARK  },
  };
  s_background = gbitmap_create_with_resource(
      backgrounds[s_palette][s_dark ? 1 : 0]);

  s_icon_clear    = load_icon(RESOURCE_ID_ICON_CLEAR,    RESOURCE_ID_ICON_CLEAR_W);
  s_icon_clear_n  = load_icon(RESOURCE_ID_ICON_CLEAR_N,  RESOURCE_ID_ICON_CLEAR_N_W);
  s_icon_partly   = load_icon(RESOURCE_ID_ICON_PARTLY,   RESOURCE_ID_ICON_PARTLY_W);
  s_icon_partly_n = load_icon(RESOURCE_ID_ICON_PARTLY_N, RESOURCE_ID_ICON_PARTLY_N_W);
  s_icon_cloud    = load_icon(RESOURCE_ID_ICON_CLOUD,    RESOURCE_ID_ICON_CLOUD_W);
  s_icon_fog      = load_icon(RESOURCE_ID_ICON_FOG,      RESOURCE_ID_ICON_FOG_W);
  s_icon_rain     = load_icon(RESOURCE_ID_ICON_RAIN,     RESOURCE_ID_ICON_RAIN_W);
  s_icon_snow     = load_icon(RESOURCE_ID_ICON_SNOW,     RESOURCE_ID_ICON_SNOW_W);
  s_icon_storm    = load_icon(RESOURCE_ID_ICON_STORM,    RESOURCE_ID_ICON_STORM_W);

  // s_icon_cond points into the set that was just replaced, so it has to be
  // resolved again — the same reason the original window_load called this.
  apply_condition(s_cond_code);
}

// Every pointer is cleared, not just freed: a failed reload would otherwise
// leave canvas_update_proc drawing freed memory, and its NULL guards are what
// turn that into a blank field instead of a crash.
static void destroy_theme_bitmaps(void) {
  GBitmap **all[] = { &s_background, &s_icon_clear, &s_icon_clear_n,
                      &s_icon_partly, &s_icon_partly_n, &s_icon_cloud,
                      &s_icon_fog, &s_icon_rain, &s_icon_snow, &s_icon_storm };
  for (unsigned i = 0; i < ARRAY_LENGTH(all); i++) {
    gbitmap_destroy(*all[i]);
    *all[i] = NULL;
  }
  s_icon_cond = NULL;
}

// Swapping themes frees before it allocates, so the peak never holds two
// backgrounds — the background is the largest single allocation on the heap.
static void apply_theme(void) {
  destroy_theme_bitmaps();
  load_theme_bitmaps();
  if (s_canvas) layer_mark_dirty(s_canvas);
}

static void window_load(Window *window) {
  s_font_time  = load_font(RESOURCE_ID_FONT_ANTONIO_58, FONT_KEY_BITHAM_42_BOLD);
  s_font_date  = load_font(RESOURCE_ID_FONT_ANTONIO_30, FONT_KEY_GOTHIC_28_BOLD);
  s_font_value = load_font(RESOURCE_ID_FONT_ANTONIO_22, FONT_KEY_GOTHIC_18_BOLD);
  s_font_batt  = load_font(RESOURCE_ID_FONT_ANTONIO_16, FONT_KEY_GOTHIC_14_BOLD);

  load_theme_bitmaps();

  s_canvas = layer_create(layer_get_bounds(window_get_root_layer(window)));
  layer_set_update_proc(s_canvas, canvas_update_proc);
  layer_add_child(window_get_root_layer(window), s_canvas);
}

static void window_unload(Window *window) {
  layer_destroy(s_canvas);
  s_canvas = NULL;

  destroy_theme_bitmaps();

  fonts_unload_custom_font(s_font_time);
  fonts_unload_custom_font(s_font_date);
  fonts_unload_custom_font(s_font_value);
  fonts_unload_custom_font(s_font_batt);
}

static void init(void) {
  strcpy(s_temp_text, "--");
  strcpy(s_hr_text, "--");
  strcpy(s_steps_text, "--");
  apply_condition(COND_UNKNOWN);

  if (persist_exists(PKEY_DATE_FORMAT)) s_date_format = persist_read_int(PKEY_DATE_FORMAT);
  if (persist_exists(PKEY_TEMP_UNIT))   s_temp_fahrenheit = persist_read_bool(PKEY_TEMP_UNIT);
  if (persist_exists(PKEY_VIBE_BT))     s_vibe_bt = persist_read_int(PKEY_VIBE_BT);
  if (persist_exists(PKEY_VIBE_HOURLY)) s_vibe_hourly = persist_read_bool(PKEY_VIBE_HOURLY);
  // Restored before the window is pushed, so window_load picks the right set
  // straight away rather than loading the light theme and swapping it out.
  if (persist_exists(PKEY_DARK_MODE))   s_dark = persist_read_bool(PKEY_DARK_MODE);
  if (persist_exists(PKEY_ALARM_PEEK))  s_flick_enabled = persist_read_bool(PKEY_ALARM_PEEK);
  if (persist_exists(PKEY_SUN_PEEK))    s_sun_peek_enabled = persist_read_bool(PKEY_SUN_PEEK);
  if (persist_exists(PKEY_LOOK_LIGHT))  s_look_enabled = persist_read_bool(PKEY_LOOK_LIGHT);
  if (persist_exists(PKEY_LOOK_GATE))   s_look_gate = persist_read_int(PKEY_LOOK_GATE);
  // Stored as one blob rather than four keys: they are written together on
  // every weather fetch and are meaningless apart.
  if (persist_exists(PKEY_SUN_TIMES))
    persist_read_data(PKEY_SUN_TIMES, s_sun, sizeof(s_sun));
  if (persist_exists(PKEY_PALETTE))     s_palette = persist_read_int(PKEY_PALETTE);

  if (persist_exists(PKEY_DAY)) {
    s_is_day = persist_read_bool(PKEY_DAY);
  }
  if (persist_exists(PKEY_COND)) {
    apply_condition(persist_read_int(PKEY_COND));
  }
  if (persist_exists(PKEY_TEMP)) {
    set_temp_text((int)persist_read_int(PKEY_TEMP));
  }

  s_window = window_create();
  window_set_background_color(s_window, ground_colour());
  window_set_window_handlers(s_window, (WindowHandlers) {
    .load = window_load,
    .unload = window_unload,
  });
  window_stack_push(s_window, true);

  time_t now = time(NULL);
  update_time(localtime(&now));
  update_health();
  update_battery(battery_state_service_peek());

  // Seed before subscribing: update_connection() vibrates on a true->false
  // edge, and without this the first callback would look like a fresh drop.
  s_connected = connection_service_peek_pebble_app_connection();

  apply_alarm_peek_setting();
  apply_look_setting();

  tick_timer_service_subscribe(MINUTE_UNIT, tick_handler);
  battery_state_service_subscribe(update_battery);
  connection_service_subscribe((ConnectionHandlers) {
    .pebble_app_connection_handler = update_connection,
  });
#if defined(PBL_HEALTH)
  health_service_events_subscribe(health_handler, NULL);
#endif

  app_message_register_inbox_received(inbox_received);
  // 128 bytes covered today's messages but left no room: Clay sends every
  // setting in one dictionary, so the panel growing would start silently
  // dropping messages rather than failing loudly.
  app_message_open(256, 64);
}

static void deinit(void) {
  if (s_peek_timer) app_timer_cancel(s_peek_timer);
  s_flick_enabled = false;
  s_sun_peek_enabled = false;
  apply_alarm_peek_setting();   // unsubscribes the tap service if it is held
  s_look_enabled = false;
  apply_look_setting();         // and the data stream, if that is held too
  tick_timer_service_unsubscribe();
  battery_state_service_unsubscribe();
  connection_service_unsubscribe();
#if defined(PBL_HEALTH)
  health_service_events_unsubscribe();
#endif
  app_message_deregister_callbacks();
  window_destroy(s_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
