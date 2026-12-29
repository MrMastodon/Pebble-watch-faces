// Walks the double-tap pairing in src/c/alarm_peek.h on the host.
//
// This is the only testable half of the gesture: the emulator has no touch
// simulation, so the touch plumbing itself can only be tried on the watch.
//
//     gcc -o /tmp/test_alarm_peek tools/test_alarm_peek.c && /tmp/test_alarm_peek

#include <stdio.h>

#include "../src/c/alarm_peek.h"

static int failures = 0;

static void check(const char *name, bool got, bool want) {
  if (got != want) {
    printf("  FAIL %s: got %d, wanted %d\n", name, got, want);
    failures++;
  }
}

int main(void) {
  uint64_t last;

  // A lone tap is never a double tap.
  last = 0;
  check("single tap", alarm_peek_is_double_tap(1000, &last), false);

  // Two taps inside the window pair up.
  last = 0;
  alarm_peek_is_double_tap(1000, &last);
  check("second tap at +1ms", alarm_peek_is_double_tap(1001, &last), true);

  // A realistic deliberate double tap.
  last = 0;
  alarm_peek_is_double_tap(1000, &last);
  check("second tap at +350ms", alarm_peek_is_double_tap(1350, &last), true);

  // Exactly at the boundary still counts.
  last = 0;
  alarm_peek_is_double_tap(1000, &last);
  check("second tap at +500ms", alarm_peek_is_double_tap(1500, &last), true);

  // One millisecond past it does not.
  last = 0;
  alarm_peek_is_double_tap(1000, &last);
  check("second tap at +501ms", alarm_peek_is_double_tap(1501, &last), false);

  // ...and that late tap becomes the start of a new pair, not a dead end.
  check("third tap pairs with the late one", alarm_peek_is_double_tap(1600, &last), true);

  // A quick triple is one double tap, not two.
  last = 0;
  alarm_peek_is_double_tap(1000, &last);
  check("triple: second fires", alarm_peek_is_double_tap(1100, &last), true);
  check("triple: third does not", alarm_peek_is_double_tap(1200, &last), false);

  // Tapping slowly never fires. 700ms apart is well clear of the window.
  last = 0;
  for (uint64_t t = 0; t < 10000; t += 700) {
    if (alarm_peek_is_double_tap(t, &last)) {
      printf("  FAIL slow tapping at t=%llu fired\n", (unsigned long long)t);
      failures++;
    }
  }

  // --- soft tap detection ------------------------------------------------
  // A watch at rest reads ~1000 mG down whichever way it is tilted. None of
  // these resting poses may look like a knock.
  uint64_t spike = 0;
  check("at rest, screen up",    alarm_peek_is_spike(0, 0, 1000, ALARM_TAP_LIGHT_MG, 1000, &spike), false);
  check("at rest, on its side",  alarm_peek_is_spike(1000, 0, 0, ALARM_TAP_LIGHT_MG, 1000, &spike), false);
  check("at rest, tilted",       alarm_peek_is_spike(580, 580, 580, ALARM_TAP_LIGHT_MG, 1000, &spike), false);

  // A firm knock clears every level.
  spike = 0;
  check("firm knock / light",  alarm_peek_is_spike(0, 0, 2600, ALARM_TAP_LIGHT_MG, 1000, &spike), true);
  spike = 0;
  check("firm knock / medium", alarm_peek_is_spike(0, 0, 2600, ALARM_TAP_MEDIUM_MG, 1000, &spike), true);

  // A gentle one clears only the light setting — which is the whole point.
  spike = 0;
  check("gentle knock / light",  alarm_peek_is_spike(0, 0, 2000, ALARM_TAP_LIGHT_MG, 1000, &spike), true);
  spike = 0;
  check("gentle knock / medium", alarm_peek_is_spike(0, 0, 2000, ALARM_TAP_MEDIUM_MG, 1000, &spike), false);

  // The direction of the knock must not matter.
  spike = 0;
  check("knock from below", alarm_peek_is_spike(0, 0, -2600, ALARM_TAP_LIGHT_MG, 1000, &spike), true);

  // One knock rings through several samples; only the first counts.
  spike = 0;
  check("ring: first sample",  alarm_peek_is_spike(0, 0, 2600, ALARM_TAP_LIGHT_MG, 1000, &spike), true);
  check("ring: +20ms ignored", alarm_peek_is_spike(0, 0, 2600, ALARM_TAP_LIGHT_MG, 1020, &spike), false);
  check("ring: +100ms ignored",alarm_peek_is_spike(0, 0, 2600, ALARM_TAP_LIGHT_MG, 1100, &spike), false);
  // ...but a genuine second knock, after the ringing has died down, does.
  check("second knock +200ms", alarm_peek_is_spike(0, 0, 2600, ALARM_TAP_LIGHT_MG, 1200, &spike), true);

  // --- dating samples from batch arrival ---------------------------------
  // A batch of 25 at 100Hz spans 240ms; the last sample is the newest.
  check("last sample is the arrival time",
        alarm_peek_sample_time(10000, 24, 25, 10) == 10000, true);
  check("first sample is 240ms older",
        alarm_peek_sample_time(10000, 0, 25, 10) == 9760, true);
  check("samples are 10ms apart",
        alarm_peek_sample_time(10000, 10, 25, 10) ==
        alarm_peek_sample_time(10000, 9, 25, 10) + 10, true);
  // Must not wrap below zero on a clock that has barely started.
  check("no underflow near zero",
        alarm_peek_sample_time(50, 0, 25, 10) == 0, true);

  if (failures == 0) {
    printf("ok: 9 double-tap + slow tapping + 12 soft-tap + 4 timing cases\n");
    return 0;
  }
  printf("%d failure(s)\n", failures);
  return 1;
}
