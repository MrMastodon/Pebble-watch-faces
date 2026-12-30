#pragma once

#include <stdint.h>

// Picking which sun event to show.
//
// The phone sends four timestamps in chronological order — today's sunrise and
// sunset, then tomorrow's — and the watch shows the first one still ahead. Two
// days rather than one so the readout stays right after today's sunset, and
// after a day when no fetch got through.
//
// A 0 means the event does not exist. That is not a transport failure: above
// the Arctic Circle the sun does not rise in midwinter or set in midsummer, and
// Open-Meteo returns null for those days. Much of Norway is up there, so this
// is an ordinary case, not an edge one.

#define SUN_EVENTS 4

// Index into the four, or -1 when none of them is both present and ahead.
// Even indices are sunrises, odd ones sunsets.
static inline int sun_next_index(int32_t now, const int32_t *events) {
  int best = -1;
  for (int i = 0; i < SUN_EVENTS; i++) {
    if (events[i] == 0) continue;          // no such event that day
    if (events[i] <= now) continue;        // already gone
    if (best < 0 || events[i] < events[best]) best = i;
  }
  return best;
}

static inline bool sun_is_rise(int index) { return (index % 2) == 0; }

// True when at least one of the four is usable, whether ahead or behind. Lets
// the face tell "no data yet" from "the sun does not rise here this week".
static inline bool sun_has_any(const int32_t *events) {
  for (int i = 0; i < SUN_EVENTS; i++) if (events[i] != 0) return true;
  return false;
}

// Which two to show: the next event, and the next one of the other kind.
//
// Not simply today's pair. Between sunrise and sunset the next sunrise is
// tomorrow's, so showing today's would put a time on screen that has already
// gone — the one mistake this readout must not make. Each is set to -1 when it
// falls outside the two days the phone sent.
static inline void sun_pair(int32_t now, const int32_t *events,
                            int *rise, int *set) {
  int next = sun_next_index(now, events);
  if (next < 0) { *rise = -1; *set = -1; return; }
  int other = (next + 1 < SUN_EVENTS) ? next + 1 : -1;
  if (sun_is_rise(next)) { *rise = next;  *set  = other; }
  else                   { *set  = next;  *rise = other; }
}
