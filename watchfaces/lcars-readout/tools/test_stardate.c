// Checks the stardate banner in src/c/stardate.h on the host.
//
//     gcc -o /tmp/test_stardate tools/test_stardate.c && /tmp/test_stardate

#include <stdio.h>
#include <string.h>

#include "../src/c/stardate.h"

static int failures = 0;

static void check(int year, int yday, int h, int m, const char *want) {
  char got[16];
  stardate_format(year, yday, h, m, got, sizeof(got));
  if (strcmp(got, want) != 0) {
    printf("  FAIL %d yday=%d %02d:%02d -> \"%s\", wanted \"%s\"\n",
           year, yday, h, m, got, want);
    failures++;
  }
}

int main(void) {
  // The day's tenth, across its whole span.
  check(2026, 363, 0, 0, "26364.0");    // midnight
  check(2026, 363, 2, 23, "26364.0");   // still the first tenth
  check(2026, 363, 2, 24, "26364.1");   // ...and over
  check(2026, 363, 12, 0, "26364.5");   // midday
  check(2026, 363, 23, 59, "26364.9");  // last minute of the day, never rolls to 10

  // Year and day edges.
  check(2026, 0, 0, 0, "26001.0");      // 1 January
  check(2026, 364, 0, 0, "26365.0");    // 31 December, common year
  check(2024, 365, 0, 0, "24366.0");    // 31 December, leap year
  check(2000, 0, 0, 0, "00001.0");      // a year ending in 00 keeps both digits
  check(2100, 0, 0, 0, "00001.0");

  // The field is seven characters wide, always.
  for (int y = 2024; y < 2030; y++) {
    for (int d = 0; d < 366; d++) {
      char s[16];
      stardate_format(y, d, 13, 37, s, sizeof(s));
      if (strlen(s) != 7) {
        printf("  FAIL %d yday=%d -> \"%s\" is %zu chars, wanted 7\n",
               y, d, s, strlen(s));
        failures++;
      }
    }
  }

  if (failures == 0) { printf("ok: 10 stardate cases + 2196 width checks\n"); return 0; }
  printf("%d failure(s)\n", failures);
  return 1;
}
