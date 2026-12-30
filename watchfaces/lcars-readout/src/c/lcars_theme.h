#pragma once

#include <pebble.h>

// Emery (Pebble Time 2): 200x228, colour, rounded corners.
#define SCREEN_W 200
#define SCREEN_H 228

// The LCARS frame — shapes, captions and the three fixed icons — is a single
// background bitmap (resources/images/background.png). Only the values below
// are drawn in code, so every coordinate here is measured against that image.
// Re-measure whenever the artwork changes.
//
// Artwork reference points (LCARS-readout_background_7.png):
//   left rail blocks   y 0..20, 22..87, 92..128, 130..171, 173..201, 203..227
//   heart icon         x 128..144, y 161..175
//   thermometer icon   x  61..68,  y 201..217
//   footprints icon    x 128..144, y 202..217
//
// The two row-2 icons are not on a shared baseline, so each value gets its own
// box rather than sharing a grid row.

// Two text colours, not one. Most fields sit on the ground, which inverts with
// the theme. LINK and the battery percentage sit *on* LCARS blocks (#AAAAFF and
// #FF5555) that keep their colour in both themes — measured, white on those is
// 2.12:1 and 3.14:1, against 9.90:1 and 6.68:1 for black. So they stay black
// whatever the theme does, and only the ground-level fields flip.
#define C_GROUND_LIGHT   GColorWhite
#define C_GROUND_DARK    GColorBlack
#define C_TEXT_LIGHT     GColorBlack   // ink on the light ground
#define C_TEXT_DARK      GColorWhite   // ...and on the dark one
// LINK and the battery sit on rail blocks whose colour changes with the
// palette, so their ink is not a constant — it comes from the generated table
// in palette_ink.h, which measures each variant and picks the better of black
// or white. It really does flip: on ochre and mono in dark mode the battery
// needs black where every other variant wants white.

// ---------------------------------------------------------------------------
// Left rail. The battery sits in the bottom block (interior y 204..226). The
// elbow's vertical run darkens a step at a time down to #AA0000 there, which is
// too dark for black text — so this one field is drawn in white, and reads
// better for it than it did on the lighter block above (7.75:1 against 6.68).
// ---------------------------------------------------------------------------
#define BATT_X 0
#define BATT_Y 209
#define BATT_W 50
#define BATT_H 15

// Bluetooth indicator in the top block (interior x 1..48, y 1..19). Shows LINK
// while connected and nothing at all when not, so a broken link reads as an
// absence rather than as another label to parse. The block is 19px tall
// against the bottom one's 23, so the glyphs sit tighter here.
#define LINK_X 0
#define LINK_Y 4
#define LINK_W 50
#define LINK_H 15

// ---------------------------------------------------------------------------
// Content column
// ---------------------------------------------------------------------------
// Quiet Time, in the block the battery vacated (interior y 174..200). The
// watchface has always honoured Quiet Time — buzz() checks it before every
// vibration — but never said so. This is the block saying it out loud.
//
// Its own block rather than sharing LINK's: that one is 19px tall, which is one
// line of Antonio 16, so a shared block would mean losing the connection
// indicator for the whole night.
#define QT_X 0
#define QT_Y 181
#define QT_W 50
#define QT_H 15

#define CONT_X 52
#define CONT_W 146

#define TIME_Y 16
#define TIME_H 56

// AM/PM, drawn only in 12-hour mode. The digits and the suffix are measured and
// centred as one block, so these are a gap and a box size rather than a fixed
// position — a fixed suffix column would make the clock jump sideways as the
// digits change width.
//
// The suffix is Antonio 16, not 22. Measured at 22 the worst case — 12:00, the
// only hour with two full-width digits — came to 148px in the 146px column and
// had to be clamped, leaving the M flush against the content edge. 16 brings it
// back inside with a margin, and a smaller suffix reads as a suffix rather than
// competing with the digits.
//
// AMPM_Y bottom-aligns the suffix on the digits' baseline, which ends at y71.
#define AMPM_GAP 3
#define AMPM_W 24
#define AMPM_H 16
#define AMPM_Y 59

// The STARDATE caption is painted into the artwork, so showing anything else
// there means covering it. Measured in the bitmap: the word sits at x63..126,
// y92..103 with *no* clearance — the orange block ends at x62 and the red bar
// starts at x127 — so this rectangle has to be exact.
#define LABEL_X 63
#define LABEL_Y 92
#define LABEL_W 64
#define LABEL_H 12

// How long the next alarm replaces the date after a double tap.
#define ALARM_PEEK_MS 5000

#define DATE_Y 109
#define DATE_H 32

// ---------------------------------------------------------------------------
// Readouts. Columns split at x125: the left column's pills end at x122, the
// right ones (VITALS/STEPS) start at x127.
// ---------------------------------------------------------------------------
#define ICON_SZ 17

// Weather icon — the only one drawn in code, since it is the only one that
// changes. Sits on the thermometer's x so the two left-column rows line up.
// It tracks the artwork's icons, not the values beside it: when the drawn
// icons move, this moves with them and the text stays put.
#define COND_ICON_X 55
#define COND_ICON_Y 160         // 17px tall, centred on the 15px heart at y161

#define COND_TEXT_X 74
#define COND_TEXT_W (122 - COND_TEXT_X)
#define COND_TEXT_Y 159
#define COND_TEXT_H 15

// The sun peek, which rides the same wrist flick as the alarm and takes over
// the SENSORS / VITALS row for its five seconds.
//
// Both labels are painted into the artwork, so showing different ones means
// overpainting — the same move the NEXT ALM peek makes on STARDATE. The fields
// below are the clear gaps between the coloured end-caps, measured off
// background_tng.png; writing outside them would eat a cap's black outline.
//
//   SENSORS sits in x62..114 (53 px)
//   VITALS  sits in x135..175 (41 px)
//
// RISE and SET rather than SUNRISE and SUNSET. SUNSET measured 40px against a
// 41px field in PIL and still came out of the watch as "SUNS...": the firmware
// rasterizer is not PIL, and a one-pixel margin is not a margin. RISE and SET
// leave 29 and 23px, and are the ordinary astronomical pair anyway.
#define SUN_L1_X 62
#define SUN_L1_W 53
#define SUN_L2_X 135
#define SUN_L2_W 41
#define SUN_LABEL_Y 140
#define SUN_LABEL_H 14

// The value band holds nothing but the painted heart (x128..144, y161..175);
// everything else from y154 to y181 is ground, and the next painted element
// starts at y182. So the whole band can be cleared and rewritten.
#define SUN_BAND_Y 154
#define SUN_BAND_H 28
#define SUN_VAL_Y 159
#define SUN_VAL_H 20

// The values get wider boxes than their labels, centred on them. They have to:
// the widest HH:MM in Antonio 22 is "20:00" at 47px, which does not fit the
// 41px gap VITALS sits in. The band is cleared end to end, so there is nothing
// in the way of spilling past the label's width.
#define SUN_V1_X 58
#define SUN_V1_W 60
#define SUN_V2_X 125
#define SUN_V2_W 60

#define HR_TEXT_X 147           // right of the heart
#define HR_TEXT_W (198 - HR_TEXT_X)
#define HR_TEXT_Y 159
#define HR_TEXT_H 15

// Shares COND_TEXT_X so the two left-column values line up, even though the
// thermometer glyph is narrower than the weather icon above it.
#define TEMP_TEXT_X COND_TEXT_X
#define TEMP_TEXT_W (122 - TEMP_TEXT_X)
#define TEMP_TEXT_Y 200
#define TEMP_TEXT_H 16

#define STEPS_TEXT_X 147        // right of the footprints
#define STEPS_TEXT_W (198 - STEPS_TEXT_X)
#define STEPS_TEXT_Y 200
#define STEPS_TEXT_H 16

// ---------------------------------------------------------------------------
// Weather condition codes exchanged with the phone (our own enum, mapped from
// WMO codes in src/pkjs/index.js).
// ---------------------------------------------------------------------------
// Settings from the Clay panel. Values must match src/pkjs/config.js.
// Colour palettes. Ground and ink belong to the theme; a palette only moves
// the LCARS shapes. Order must match PALETTES in tools/prep_background.py and
// the rows of s_palette_ink.
typedef enum {
  PAL_TNG   = 0,
  PAL_BLUE  = 1,
  PAL_OCHRE = 2,
  PAL_ALERT = 3,
  PAL_MONO  = 4,
  PAL_COUNT = 5,
} Palette;

typedef enum {
  DATE_DMY = 0,   // 31.12.2026
  DATE_MDY = 1,   // 12.31.2026
  DATE_ISO = 2,   // 2026-12-31
  // Appended rather than inserted: these are the values persisted on the watch
  // and sent by the settings panel, so the existing three cannot shift.
  DATE_STARDATE = 3,   // 26364.5
} DateFormat;

typedef enum {
  VIBE_OFF   = 0,
  VIBE_SHORT = 1,
  VIBE_LONG  = 2,
} VibeStrength;

typedef enum {
  COND_UNKNOWN = 0,
  COND_CLEAR   = 1,
  COND_PARTLY  = 2,
  COND_CLOUD   = 3,
  COND_FOG     = 4,
  COND_DRIZZLE = 5,
  COND_RAIN    = 6,
  COND_FZRAIN  = 7,
  COND_SNOW    = 8,
  COND_SHOWERS = 9,
  COND_SNOWSH  = 10,
  COND_STORM   = 11,
  COND_LAST_REAL = COND_STORM,
  // Failure states from the phone, so an empty readout can be told apart from
  // a broken one when debugging on the wrist. Numbered clear of the real
  // conditions so those can grow without colliding.
  COND_NO_LOCATION = 90,
  COND_NO_NET      = 91,
  // Refused, as opposed to merely unavailable. The user can act on these two,
  // and the watchface stops retrying once it sees them.
  COND_LOC_DENIED  = 92,
  COND_NET_DENIED  = 93,
} WeatherCondition;
