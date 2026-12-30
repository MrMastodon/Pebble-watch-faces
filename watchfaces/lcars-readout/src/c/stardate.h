#pragma once

#include <stdio.h>
#include <stddef.h>

// A stardate for the STARDATE banner, which until now showed an ordinary
// Gregorian date and so made its own label a lie.
//
// The shape is the TNG one — five digits, a point, one more — built entirely
// from the real date and time so it stays honest:
//
//     YY DDD . T      26364.5
//     │  │     └ tenth of the day elapsed, so it moves every 2h24m
//     │  └────── day of the year, 1..366
//     └───────── last two digits of the year
//
// Screen conventions anchor stardate 41000 to 2364, which runs negative for any
// real year, so fan calculators pick an arbitrary offset to dodge that. This
// does not: every digit is derived, nothing is invented, and it still reads as
// a stardate at a glance.
//
// Needs no glyphs beyond digits and a point, both already in FONT_ANTONIO_30.
static inline void stardate_format(int year, int yday, int hour, int minute,
                                   char *out, size_t n) {
  int day = yday + 1;                       // tm_yday counts from 0
  int tenth = (hour * 60 + minute) * 10 / 1440;
  snprintf(out, n, "%02d%03d.%d", year % 100, day, tenth);
}
