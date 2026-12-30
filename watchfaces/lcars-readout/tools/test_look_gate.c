// Checks the look-sensitivity gate in src/c/look_gate.h on the host.
//
//     gcc -o /tmp/test_look_gate tools/test_look_gate.c && /tmp/test_look_gate

#include <stdbool.h>
#include <stdio.h>

#include "../src/c/look_gate.h"

static int failures = 0;

static void check(const char *what, bool got, bool want) {
  if (got != want) {
    printf("  FAIL %s -> %s, wanted %s\n", what,
           got ? "lit" : "dark", want ? "lit" : "dark");
    failures++;
  }
}

// Reports whether the light came on while feeding `n` samples at (x, y),
// with the look reported on the first of them.
static bool run(int level, int x, int y, int n) {
  LookGateState g = { 0 };
  for (int i = 0; i < n; i++)
    if (look_gate_feed(&g, level, i == 0, x, y)) return true;
  return false;
}

int main(void) {
  // Prompt is what shipped: the first sample lights it.
  check("prompt, one sample", run(LOOK_GATE_PROMPT, 0, 100, 1), true);

  // Steady wants the pose to survive three samples, and in a tighter window.
  check("steady, one sample",    run(LOOK_GATE_STEADY, 0, 100, 1), false);
  check("steady, two samples",   run(LOOK_GATE_STEADY, 0, 100, 2), false);
  check("steady, three samples", run(LOOK_GATE_STEADY, 0, 100, 3), true);

  // A pose the library accepts but steady does not: y=140 is inside 150, past 120.
  check("steady rejects y=140",  run(LOOK_GATE_STEADY, 0, 140, 10), false);
  check("prompt accepts y=140",  run(LOOK_GATE_PROMPT, 0, 140, 1), true);

  // Same for the sideways tilt: |x|=500 is inside 550, past 450.
  check("steady rejects x=500",  run(LOOK_GATE_STEADY, 500, 100, 10), false);
  check("firm rejects x=400",    run(LOOK_GATE_FIRM, 400, 80, 10), false);
  check("firm accepts x=300",    run(LOOK_GATE_FIRM, 300, 80, 10), true);

  // hold is the number of *extra* samples, so firm lights on the fifth.
  check("firm, four samples",    run(LOOK_GATE_FIRM, 0, 80, 4), false);
  check("firm, five samples",    run(LOOK_GATE_FIRM, 0, 80, 5), true);

  // The run must be consecutive: a wobble out of the window starts it over.
  {
    LookGateState g = { 0 };
    bool lit = false;
    // Two in the window, a wobble out, then two more. Without the restart the
    // four would be enough; with it they are two separate runs of two.
    int ys[] = { 100, 100, 200, 100, 100 };
    for (int i = 0; i < 5 && !lit; i++)
      lit = look_gate_feed(&g, LOOK_GATE_STEADY, i == 0, 0, ys[i]);
    check("a wobble restarts the run", lit, false);
  }

  // Holding it a moment longer still works: look.h will not report the raise
  // again, so the gate has to keep counting on its own.
  {
    LookGateState g = { 0 };
    bool lit = false;
    // Reported while still at 140, which steady rejects, then tilted further.
    int ys[] = { 140, 140, 100, 100, 100 };
    for (int i = 0; i < 5 && !lit; i++)
      lit = look_gate_feed(&g, LOOK_GATE_STEADY, i == 0, 0, ys[i]);
    check("tilting further still lights", lit, true);
  }

  // A look that never settles gives up rather than lighting up much later.
  {
    LookGateState g = { 0 };
    bool lit = false;
    for (int i = 0; i < 40 && !lit; i++)
      lit = look_gate_feed(&g, LOOK_GATE_STEADY, i == 0, 0, i < 30 ? 300 : 100);
    check("gives up after 2 s", lit, false);
  }

  if (failures == 0) { printf("ok: 14 gate cases across three levels\n"); return 0; }
  printf("%d failure(s)\n", failures);
  return 1;
}
