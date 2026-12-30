#pragma once

#include <stdbool.h>
#include <stdlib.h>

// How deliberate a look has to be before the screen lights.
//
// look.h fires on the *first* sample that lands in the reading pose, so an arm
// that sweeps through that angle on its way somewhere else is enough. This sits
// on top and asks for the pose to be held, in a tighter window than the library
// uses. The vendored headers are not touched; see third-party/README.md.
//
// Nothing here costs battery: these are samples the detector already delivers.
typedef enum {
  LOOK_GATE_PROMPT = 0,   // light as soon as look.h says so — what shipped
  LOOK_GATE_STEADY = 1,
  LOOK_GATE_FIRM = 2,
} LookGate;

typedef struct {
  int y_max;     // the library uses 150; lower means tilted further towards you
  int x_max;     // the library uses 550
  int hold;      // extra samples the pose must survive, at 10 Hz
} LookGateLimits;

static const LookGateLimits LOOK_GATE[] = {
  { 150, 550, 0 },   // prompt: the library's own window, no hold
  { 120, 450, 2 },   // steady: ~0.3 s
  {  90, 350, 4 },   // firm:   ~0.5 s
};

// Give up on a look that never settles, rather than lighting up long after.
#define LOOK_GATE_PATIENCE 20   // 2 s

typedef struct {
  bool pending;
  int run;      // consecutive samples inside the window
  int age;      // samples since the look was reported
} LookGateState;

// Feed every sample, with started true on the one where look_feed() returned
// LOOK_STARTED. Returns true on the sample where the light should come on.
//
// A look that is reported but not yet confirmed keeps counting, so holding the
// pose a moment longer still lights it. look.h will not report the same raise
// twice, so without that a near miss would stay dark until the arm went down.
static inline bool look_gate_feed(LookGateState *g, int level,
                                  bool started, int x, int y) {
  const LookGateLimits *l = &LOOK_GATE[level];
  if (started) { g->pending = true; g->run = 0; g->age = 0; }
  if (!g->pending) return false;
  if (++g->age > LOOK_GATE_PATIENCE) { g->pending = false; return false; }
  if (y <= l->y_max && abs(x) <= l->x_max) {
    if (++g->run > l->hold) { g->pending = false; return true; }
  } else {
    g->run = 0;
  }
  return false;
}
