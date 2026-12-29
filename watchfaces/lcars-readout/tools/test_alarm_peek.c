// Walks the double-flick pairing in src/c/alarm_peek.h on the host.
//
// The emulator can deliver tap events (emu-tap), but not two of them close
// enough together to pair — each CLI call takes about a second. So the window
// itself is checked here.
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

  // A lone tap is never a double flick.
  last = 0;
  check("single flick", alarm_peek_is_double_tap(1000, &last), false);

  // Two taps inside the window pair up.
  last = 0;
  alarm_peek_is_double_tap(1000, &last);
  check("second flick at +1ms", alarm_peek_is_double_tap(1001, &last), true);

  // A realistic deliberate double flick.
  last = 0;
  alarm_peek_is_double_tap(1000, &last);
  check("second flick at +350ms", alarm_peek_is_double_tap(1350, &last), true);

  // Exactly at the boundary still counts.
  last = 0;
  alarm_peek_is_double_tap(1000, &last);
  check("second flick at +500ms", alarm_peek_is_double_tap(1500, &last), true);

  // One millisecond past it does not.
  last = 0;
  alarm_peek_is_double_tap(1000, &last);
  check("second flick at +501ms", alarm_peek_is_double_tap(1501, &last), false);

  // ...and that late tap becomes the start of a new pair, not a dead end.
  check("third flick pairs with the late one", alarm_peek_is_double_tap(1600, &last), true);

  // A quick triple is one double flick, not two.
  last = 0;
  alarm_peek_is_double_tap(1000, &last);
  check("triple flick: second fires", alarm_peek_is_double_tap(1100, &last), true);
  check("triple flick: third does not", alarm_peek_is_double_tap(1200, &last), false);

  // Tapping slowly never fires. 700ms apart is well clear of the window.
  last = 0;
  for (uint64_t t = 0; t < 10000; t += 700) {
    if (alarm_peek_is_double_tap(t, &last)) {
      printf("  FAIL slow flicking at t=%llu fired\n", (unsigned long long)t);
      failures++;
    }
  }

  if (failures == 0) {
    printf("ok: 9 double-flick cases + slow flicking\n");
    return 0;
  }
  printf("%d failure(s)\n", failures);
  return 1;
}
