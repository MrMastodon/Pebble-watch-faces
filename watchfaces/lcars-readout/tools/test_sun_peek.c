// Checks the sun-event selection in src/c/sun_peek.h on the host.
//
//     gcc -o /tmp/test_sun_peek tools/test_sun_peek.c && /tmp/test_sun_peek

#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>

#include "../src/c/sun_peek.h"

static int failures = 0;

static void check(const char *what, int got, int want) {
  if (got != want) {
    printf("  FAIL %s -> %d, wanted %d\n", what, got, want);
    failures++;
  }
}

int main(void) {
  // A normal day: rise 07:00, set 16:00, then the same tomorrow.
  int32_t day[SUN_EVENTS] = { 7*3600, 16*3600, 31*3600, 40*3600 };

  check("before dawn",     sun_next_index(6*3600,  day), 0);
  check("at dawn exactly", sun_next_index(7*3600,  day), 1);  // gone the moment it arrives
  check("midday",          sun_next_index(12*3600, day), 1);
  check("after sunset",    sun_next_index(17*3600, day), 2);  // tomorrow's sunrise
  check("late tomorrow",   sun_next_index(39*3600, day), 3);
  check("past all four",   sun_next_index(41*3600, day), -1);

  check("dawn is a rise",  sun_is_rise(0), true);
  check("dusk is not",     sun_is_rise(1), false);
  check("tomorrow's dawn", sun_is_rise(2), true);

  // Polar night: no sunrise or sunset at all. Not a failure — the sun stays
  // down, and the phone sends nulls as zeros.
  int32_t polar[SUN_EVENTS] = { 0, 0, 0, 0 };
  check("polar night",      sun_next_index(12*3600, polar), -1);
  check("polar has none",   sun_has_any(polar), false);
  check("normal day has",   sun_has_any(day), true);

  // The turn into polar night: today still has both, tomorrow has neither.
  int32_t turning[SUN_EVENTS] = { 7*3600, 16*3600, 0, 0 };
  check("last dusk",        sun_next_index(12*3600, turning), 1);
  check("after last dusk",  sun_next_index(17*3600, turning), -1);
  check("turning has some", sun_has_any(turning), true);

  // Coming out of it: no event today, but tomorrow the sun returns.
  int32_t returning[SUN_EVENTS] = { 0, 0, 31*3600, 40*3600 };
  check("sun returns",      sun_next_index(12*3600, returning), 2);

  // Zeros must never be chosen as "earliest" just because they are smallest.
  // Note the explicit zero guard in sun_next_index is belt-and-braces: a real
  // `now` is a unix timestamp, so `events[i] <= now` already rejects 0. A
  // mutation that deletes the guard therefore still passes this — kept anyway,
  // because relying on that is accidental rather than intended.
  int32_t gap[SUN_EVENTS] = { 0, 16*3600, 0, 40*3600 };
  check("skips the holes",  sun_next_index(6*3600, gap), 1);

  // Which pair gets shown.
  {
    int r, s;
    sun_pair(6*3600, day, &r, &s);
    check("dawn: rise idx", r, 0); check("dawn: set idx", s, 1);

    // The case that matters: midday. The next sunrise is TOMORROW's, so
    // showing today's would display a time that has already passed.
    sun_pair(12*3600, day, &r, &s);
    check("midday: rise is tomorrow", r, 2); check("midday: set is today", s, 1);

    sun_pair(17*3600, day, &r, &s);
    check("after dusk: rise", r, 2); check("after dusk: set", s, 3);

    // Past the end of the two days we were sent: one of the pair runs out.
    sun_pair(39*3600, day, &r, &s);
    check("late: set idx", s, 3); check("late: rise unknown", r, -1);

    sun_pair(12*3600, polar, &r, &s);
    check("polar: no rise", r, -1); check("polar: no set", s, -1);

    // Into polar night: today has a last sunset, but no sunrise follows it.
    // Index 2 exists but holds 0, so the row renders it as --:--. The pairing
    // reports the slot; whether it has a time in it is format_sun()'s problem.
    sun_pair(12*3600, turning, &r, &s);
    check("last dusk: set", s, 1); check("last dusk: rise slot empty", r, 2);
  }

  if (failures == 0) { printf("ok: 29 sun-event and pairing cases incl. polar day and night\n"); return 0; }
  printf("%d failure(s)\n", failures);
  return 1;
}
