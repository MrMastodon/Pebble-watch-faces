#pragma once

#include <stdbool.h>
#include <stdint.h>

// Double-flick timing, kept apart from the watchface so tools/test_alarm_peek.c
// can exercise it on the host.
//
// The gesture is two quick flicks of the wrist, read by the accelerometer's tap
// detector. Touch was tried first and does not work: Pebble withholds touch
// events from watchfaces on purpose, and the watch reports touch as available
// anyway, so there is no way to discover that except by trying it on the wrist.
//
// Pebble has no double-anything recognizer, so the pairing is ours to do.
//
// 500ms. Two deliberate flicks land further apart than two taps on a phone, and
// the detector adds its own latency. Too generous and ordinary arm movement
// starts pairing up; the cost of that is five seconds of alarm where the date
// should be, which is mild enough to err on the forgiving side.
#define ALARM_PEEK_WINDOW_MS 500

// Feed every tap event here. Returns true on the second flick of a pair.
//
// *last_ms is the caller's one piece of state; seed it to 0. It is cleared on a
// match so a third flick starts a fresh pair rather than pairing with the
// second — otherwise three quick flicks would fire twice, which is not what
// anybody means by flicking twice.
static inline bool alarm_peek_is_double_tap(uint64_t now_ms, uint64_t *last_ms) {
  bool paired = (*last_ms != 0) && (now_ms - *last_ms <= ALARM_PEEK_WINDOW_MS);
  *last_ms = paired ? 0 : now_ms;
  return paired;
}
