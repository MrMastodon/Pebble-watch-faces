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
