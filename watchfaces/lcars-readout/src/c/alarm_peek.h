#pragma once

#include <stdbool.h>
#include <stdint.h>

// Double-tap timing, kept apart from the watchface so tools/test_alarm_peek.c
// can exercise it on the host.
//
// Pebble has no double-tap recognizer of any kind, so the pairing is ours to
// do. The taps come from the accelerometer, not the touchscreen: touch is
// deliberately withheld from watchfaces by the firmware.
//
// 500ms, not the 300 a touchscreen would want. Two deliberate knuckle taps on
// a watch land further apart than two finger taps on a phone, and the
// accelerometer adds its own detection latency on top. Too generous and stray
// arm movement starts pairing up; the cost of that is five seconds of alarm
// where the date should be, which is mild enough to err on the forgiving side
// until it proves annoying.
#define ALARM_PEEK_WINDOW_MS 500

// Feed every touchdown here. Returns true on the second tap of a pair.
//
// *last_ms is the caller's one piece of state; seed it to 0. It is cleared on a
// match so a third tap starts a fresh pair rather than pairing with the second
// — otherwise a quick triple tap would fire twice, which is not what anybody
// means by tapping twice.
static inline bool alarm_peek_is_double_tap(uint64_t now_ms, uint64_t *last_ms) {
  bool paired = (*last_ms != 0) && (now_ms - *last_ms <= ALARM_PEEK_WINDOW_MS);
  *last_ms = paired ? 0 : now_ms;
  return paired;
}

// ---------------------------------------------------------------------------
// Soft taps
// ---------------------------------------------------------------------------
//
// The firmware's own tap detector has a fixed threshold and the SDK exposes no
// way to change it — accel_tap_service_subscribe() takes a handler and nothing
// else. Reaching it takes a firm knock. Detecting a gentler one means reading
// raw accelerometer samples and deciding for ourselves.
//
// Thresholds are in milli-G above resting gravity. A watch at rest reads about
// 1000 mG along whichever axis is down, so what matters is how far the
// magnitude departs from that, not its absolute value — that way the gesture
// works whatever angle the wrist is at.
#define ALARM_TAP_MEDIUM_MG 1500
#define ALARM_TAP_LIGHT_MG   900

// One knock rings through several samples, so a spike that has just been
// counted is ignored for this long rather than counted again.
#define ALARM_TAP_REFRACTORY_MS 120

// Samples arrive in batches. Rather than trust AccelData.timestamp — the
// emulator does not fill it with anything usable for injected data, and a
// batch spans a quarter second, half the double-tap window — each sample is
// dated backwards from when its batch arrived, at the known sampling interval.
// Deterministic, and it does not depend on the SDK populating a field.
static inline uint64_t alarm_peek_sample_time(uint64_t batch_arrival_ms,
                                              uint32_t index, uint32_t count,
                                              uint32_t interval_ms) {
  uint64_t back = (uint64_t)(count - 1 - index) * interval_ms;
  return (back > batch_arrival_ms) ? 0 : batch_arrival_ms - back;
}

// Squared magnitude, to keep a square root out of a path that runs on every
// sample. Values are small enough that int32 cannot overflow: 4000 mG on all
// three axes is 48 million.
static inline int32_t alarm_peek_magnitude_sq(int16_t x, int16_t y, int16_t z) {
  return (int32_t)x * x + (int32_t)y * y + (int32_t)z * z;
}

// Feed every raw sample here. Returns true once per distinct knock.
//
// *last_spike_ms is the caller's state; seed it to 0. The refractory period is
// what turns a ringing spike into a single reported tap.
static inline bool alarm_peek_is_spike(int16_t x, int16_t y, int16_t z,
                                       int32_t threshold_mg,
                                       uint64_t now_ms, uint64_t *last_spike_ms) {
  int32_t limit = 1000 + threshold_mg;
  if (alarm_peek_magnitude_sq(x, y, z) < limit * limit) return false;
  if (*last_spike_ms != 0 && now_ms - *last_spike_ms < ALARM_TAP_REFRACTORY_MS) {
    return false;
  }
  *last_spike_ms = now_ms;
  return true;
}
