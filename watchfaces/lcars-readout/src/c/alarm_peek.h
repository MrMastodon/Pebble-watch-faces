#pragma once

#include <stdbool.h>
#include <stdint.h>

// Double-tap timing, kept apart from the watchface so tools/test_alarm_peek.c
// can exercise it on the host. The emulator cannot simulate touch at all —
// there is no emu-touch, only emu-tap for the accelerometer — so this is the
// only part of the gesture that can be tested anywhere but on the wrist.
//
// Pebble has no double-tap recognizer: tap_recognizer_create() documents itself
// as "a single tap from a single finger" and takes no tap count. So the pairing
// is ours to do.
#define ALARM_PEEK_WINDOW_MS 300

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
