#!/usr/bin/env python3
"""Turn the hand-designed background into a build-ready Pebble bitmap.

Two things have to happen before the artwork can be shipped:

1. **Flatten the alpha onto white.** The design is drawn on transparency, and
   the watchface has an opaque white ground.
2. **Snap every pixel to the Pebble-64 palette** (each channel to one of
   00/55/AA/FF). The watch can only show those 64 colours, so this is what it
   will render regardless — doing it here means the checked-in PNG is exactly
   what appears on the wrist, and any colour that shifts is visible in review
   rather than a surprise on the watch.

    python3 tools/prep_background.py
"""

import glob
import os
import re

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
IMAGES = os.path.join(HERE, "..", "resources", "images")
INK_HEADER = os.path.join(HERE, "..", "src", "c", "palette_ink.h")


def dest(name, dark):
    """Where a variant is written."""
    return os.path.join(IMAGES, f"background_{name}{'_dark' if dark else ''}.png")


LEVELS = np.array([0, 85, 170, 255])

# ---------------------------------------------------------------------------
# Palettes
# ---------------------------------------------------------------------------
#
# There is no authoritative LCARS palette — the sources online disagree and none
# is tied to Okuda's production material. It matters less than it sounds:
# Pebble-64 has four levels per channel, so #FF8800 and #FFCE63, the two values
# the sources most agree on, both snap to #FFAA55 — exactly the amber the
# artwork already uses. Palettes are therefore built inside Pebble-64 rather
# than lifted as hex values.
#
# Ground and ink (#FFFFFF/#000000) belong to the theme, not the palette, and are
# left alone here. What each palette maps is the twelve design colours.
TNG = {
    "elbow":    (170,  85, 170),   # the big curve
    "rail_1":   (255, 170,  85),   # lower elbow, top of the vertical run
    "rail_2":   (255,  85,  85),   # ...one step darker
    "rail_3":   (255,   0,   0),   # ...and another
    "rail_4":   (170,   0,   0),   # the bottom block, darkest, carries the battery
    "bar":      (170, 170, 255),   # LINK block and the long bars
    "capsule":  (255, 170, 255),   # light capsules
    "segment":  (255,  85, 170),   # pink segments
    "pill":     ( 85,  85, 170),   # pills and end caps
    "accent":   (  0,   0,  85),
    "fringe_a": (170,  85,  85),
    "fringe_b": (255, 170, 170),
}

# Each palette gives a colour per role. The rail roles must stay in descending
# lightness: the run has to keep darkening downward, and the bottom block has to
# stay the darkest thing on the face. That is a property of these tables, not
# something that falls out for free.
PALETTES = {
    "tng": dict(TNG),
    "blue": {
        "elbow":   ( 85,  85, 170), "rail_1": (170, 170, 255),
        "rail_2":  ( 85, 170, 255), "rail_3": ( 85, 170, 170),
        "rail_4":  (  0,  85, 170), "bar":    (170, 170, 170),
        "capsule": (170, 170, 255), "segment":( 85, 170, 255),
        "pill":    ( 85,  85, 170), "accent": (  0,   0,  85),
        "fringe_a":( 85, 170, 170), "fringe_b":(170, 170, 255),
    },
    "ochre": {
        "elbow":   (170,  85,   0), "rail_1": (255, 170,   0),
        "rail_2":  (170, 170,  85), "rail_3": (170,  85,  85),
        "rail_4":  ( 85,  85,   0), "bar":    (255, 170,  85),
        "capsule": (255, 255, 170), "segment":(170, 170,   0),
        "pill":    (170,  85,   0), "accent": ( 85,  85,   0),
        "fringe_a":(170,  85,  85), "fringe_b":(255, 255, 170),
    },
    "alert": {
        "elbow":   (170,   0,   0), "rail_1": (255, 170,   0),
        "rail_2":  (255,  85,  85), "rail_3": (255,   0,   0),
        "rail_4":  (170,   0,   0), "bar":    (255, 170,  85),
        "capsule": (255, 170, 170), "segment":(255,  85,  85),
        "pill":    (170,   0,   0), "accent": ( 85,   0,   0),
        "fringe_a":(170,  85,  85), "fringe_b":(255, 170, 170),
    },
    # Only the four greys Pebble-64 has — and two of them are the ground and the
    # ink, so a greyscale palette cannot keep shapes clear of them. It uses all
    # four and inverts wholesale in dark mode instead; see INVERT_DARK.
    "mono": {
        "elbow":   (170, 170, 170), "rail_1": (255, 255, 255),
        "rail_2":  (170, 170, 170), "rail_3": ( 85,  85,  85),
        "rail_4":  (  0,   0,   0), "bar":    (170, 170, 170),
        "capsule": (255, 255, 255), "segment":(170, 170, 170),
        "pill":    ( 85,  85,  85), "accent": (  0,   0,   0),
        "fringe_a":( 85,  85,  85), "fringe_b":(170, 170, 170),
    },
}

GROUND_LIGHT, INK_LIGHT = (255, 255, 255), (0, 0, 0)

# Greyscale is the one palette whose shapes cannot avoid the ground and the ink
# — there are only four greys and two of them are taken. So its dark variant is
# a straight inversion of the whole image rather than a ground/ink swap. That is
# also what anyone means by inverting a black-and-white picture.
INVERT_DARK = {"mono"}


def longest_run(mask):
    """Longest horizontal or vertical unbroken run of this colour.

    Bounding-box density fails here: pills and end caps are solid but
    scattered across the whole canvas, so collectively they look as sparse
    as noise. Run length asks the question that actually matters — does
    this colour ever fill a solid stretch, or is it always a thin fringe?
    """
    best = 0
    for grid in (mask, mask.T):
        for line in grid:
            run = 0
            for v in line:
                run = run + 1 if v else 0
                if run > best:
                    best = run
    return best


def contrast(a, b):
    def lum(c):
        ch = []
        for v in c:
            v /= 255.0
            ch.append(v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4)
        return 0.2126 * ch[0] + 0.7152 * ch[1] + 0.0722 * ch[2]
    la, lb = lum(a), lum(b)
    hi, lo = max(la, lb), min(la, lb)
    return (hi + 0.05) / (lo + 0.05)


def apply_palette(light, palette):
    """Recolour the twelve design colours. Ground and ink are untouched."""
    out = light.copy()
    for role, src in TNG.items():
        out[(light == np.array(src)).all(-1)] = palette[role]
    return out


# Dark mode is a recolour of the finished bitmap, not a second trip through the
# pipeline. By then the fringe folding has happened, so the variant carries the
# same colour count and stays inside the 16-entry 4BitPalette budget.
#
# Ground and ink swap. The LCARS shapes keep their colours — light-on-black is
# what LCARS looked like in the first place — except decorative ones that go
# murky against black. Blocks are left alone even when dark: they have their own
# outline and carry text, so they still read. A pill nine pixels wide does not.
DARK_MIN_CONTRAST = 4.0
BLOCK_RUN = 20          # longest solid run that marks a colour as a block


def invert(img):
    return 255 - img


def to_dark(light, roles_by_colour):
    out = light.copy()
    out[(light == np.array(GROUND_LIGHT)).all(-1)] = INK_LIGHT
    out[(light == np.array(INK_LIGHT)).all(-1)] = GROUND_LIGHT

    for colour, is_block in roles_by_colour.items():
        if is_block or contrast(colour, INK_LIGHT) >= DARK_MIN_CONTRAST:
            continue
        # Lift it to the lightest Pebble-64 colour of the same hue family that
        # clears the bar, so it stays recognisably the same element.
        best = max(
            (c for c in _pebble64() if contrast(c, INK_LIGHT) >= DARK_MIN_CONTRAST),
            key=lambda c: -sum((np.array(c) - np.array(colour)) ** 2),
        )
        out[(light == np.array(colour)).all(-1)] = best
    return out


def _pebble64():
    return [(r, g, b) for r in LEVELS for g in LEVELS for b in LEVELS]


def classify_roles(img):
    """Which colours are blocks and which are decoration.

    Reuses the question the fringe analysis asks: does this colour ever fill a
    solid stretch? A block does; a pill scattered across the canvas does not.
    """
    roles = {}
    for col in np.unique(img.reshape(-1, 3), axis=0):
        c = tuple(int(v) for v in col)
        if c in (GROUND_LIGHT, INK_LIGHT):
            continue
        roles[c] = longest_run((img == col).all(-1)) >= BLOCK_RUN
    return roles


# The lower elbow's vertical run darkens downward, a step at a time. The
# artwork draws it as orange/orange/salmon/red; this deepens it to
# orange/salmon/red/dark-red so the bottom block is genuinely the darkest thing
# on the face, and the battery reads white against it.
#
# Region-limited on purpose. A plain colour map would be wrong: #FF5555 is also
# the VITALS pill, the bar at y142 and a fleck at y78, none of which should
# move. Only the left rail below the elbow's corner is touched.
RAIL_RAMP = [
    ((130, 171), (255, 170, 85), (255, 85, 85)),
    ((173, 201), (255, 85, 85), (255, 0, 0)),
    ((203, 227), (255, 0, 0), (170, 0, 0)),
]
RAIL_X_END = 52          # the content column starts here


def ramp_rail(img):
    """Deepen the lower elbow, in place."""
    for (y0, y1), src, dst in RAIL_RAMP:
        band = img[y0:y1 + 1, :RAIL_X_END]
        band[(band == np.array(src)).all(-1)] = dst
    return img


def find_source():
    """Newest LCARS-readout_background*.png, by trailing revision number.

    The artwork gets re-uploaded under a bumped suffix each revision, so
    picking the highest one beats hardcoding a name that goes stale.
    """
    candidates = glob.glob(os.path.join(IMAGES, "LCARS-readout_background*.png"))
    if not candidates:
        raise SystemExit("no LCARS-readout_background*.png in resources/images")

    def revision(path):
        m = re.search(r"_(\d+)\.png$", path)
        return int(m.group(1)) if m else 0

    return max(candidates, key=revision)


def main():
    src_path = find_source()
    print(f"source: {os.path.basename(src_path)}")
    src = Image.open(src_path)
    if src.size != (200, 228):
        raise SystemExit(f"expected 200x228, got {src.size}")

    flat = Image.alpha_composite(
        Image.new("RGBA", src.size, (255, 255, 255, 255)), src.convert("RGBA")
    ).convert("RGB")

    a = np.asarray(flat).astype(int)
    snapped = LEVELS[np.abs(a[..., None] - LEVELS).argmin(-1)].astype(np.uint8)

    # Snapping antialiased edges leaves a tail of fringe colours. Separating
    # them from real design colours by pixel count alone gets it wrong — a
    # small solid block can be rarer than a fringe smeared over the whole
    # canvas. Compactness is the reliable signal: a design colour fills its
    # bounding box, a fringe scatters thinly across the image.
    #
    # Folding the fringes away keeps the palette under 16 entries, which lets
    # the bitmap ship as 4BitPalette for 22 KB of heap instead of 45 KB.
    MIN_SHARE = 0.015   # this common is structural whatever shape it takes
    MIN_RUN = 4         # ...otherwise it must form a solid run somewhere

    total = snapped.shape[0] * snapped.shape[1]
    colours = np.unique(snapped.reshape(-1, 3), axis=0)

    keep, drop = [], []
    for col in colours:
        c = col.astype(int)
        # The only true neutrals in Pebble-64 are #000000/#555555/#AAAAAA/
        # #FFFFFF. The mid two only ever arise as antialiasing between ink and
        # paper, so they are resolved along that axis rather than kept.
        neutral_fringe = c.max() == c.min() and 0 < c[0] < 255
        mask = (snapped == col).all(-1)
        n = int(mask.sum())
        if not neutral_fringe and (n / total >= MIN_SHARE or longest_run(mask) >= MIN_RUN):
            keep.append(col)
        else:
            drop.append(col)

    keep_arr = np.array(keep, dtype=int)
    flatpx = snapped.reshape(-1, 3)
    for col in drop:
        c = col.astype(int)
        if c.max() == c.min():
            target = np.array([0, 0, 0]) if c.mean() < 128 else np.array([255, 255, 255])
        else:
            target = keep_arr[(((keep_arr - c) ** 2).sum(1)).argmin()]
        flatpx[(flatpx == col).all(1)] = target
    snapped = flatpx.reshape(snapped.shape)

    snapped = ramp_rail(snapped.astype(int)).astype(np.uint8)

    before = len(set(map(tuple, a.reshape(-1, 3))))
    after = len(set(map(tuple, snapped.reshape(-1, 3))))
    moved = int((snapped != a).any(-1).sum())
    print(f"  colours {before} -> {after}  "
          f"({len(drop)} rare colours folded into nearest)")
    print(f"  pixels shifted: {moved} ({100 * moved / (200 * 228):.1f}%)")

    base = snapped.astype(int)
    roles = classify_roles(base)
    ink_rows = []
    warned = False

    for name, palette in PALETTES.items():
        light = apply_palette(base, palette)
        # Roles are a property of the shape, not the colour, so they are mapped
        # across with it rather than recomputed per palette.
        light_roles = {palette[role]: roles[src] for role, src in TNG.items()
                       if src in roles}
        dark = invert(light) if name in INVERT_DARK else to_dark(light, light_roles)

        for variant, img in ((False, light), (True, dark)):
            path = dest(name, variant)
            Image.fromarray(img.astype(np.uint8), "RGB").save(path, optimize=True)
            n = len(set(map(tuple, img.reshape(-1, 3))))
            flag = "  WARNING: over 16, loses 4BitPalette" if n > 16 else ""
            print(f"wrote {os.path.relpath(path):44} "
                  f"({os.path.getsize(path):>5} B, {n:>2} colours){flag}")
            if n > 16:
                warned = True

            # The two labels on the rail sit on blocks that change colour with
            # the palette, so their ink cannot be hardcoded. Pick whichever of
            # black or white reads better on each, and let the watchface look
            # it up.
            link_bg = tuple(int(v) for v in img[10, 25])
            quiet_bg = tuple(int(v) for v in img[187, 25])
            batt_bg = tuple(int(v) for v in img[215, 25])
            def pick(bg):
                w, b = contrast(bg, (255, 255, 255)), contrast(bg, (0, 0, 0))
                # The ARGB8 form, not GColorWhite: the compound literal that
                # macro expands to is not a constant initializer.
                return ("GColorWhiteARGB8", w) if w > b else ("GColorBlackARGB8", b)
            link_ink, link_c = pick(link_bg)
            quiet_ink, quiet_c = pick(quiet_bg)
            batt_ink, batt_c = pick(batt_bg)
            ink_rows.append((name, variant, link_ink, link_c,
                             quiet_ink, quiet_c, batt_ink, batt_c))
            if min(link_c, quiet_c, batt_c) < 4.5:
                print(f"    WARNING: {name}{'/dark' if variant else ''} label "
                      f"contrast {min(link_c, quiet_c, batt_c):.2f}:1, under 4.5")

    with open(INK_HEADER, "w") as f:
        f.write("""#pragma once

// GENERATED by tools/prep_background.py — do not edit.
//
// LINK, QUIET and the battery sit on rail blocks that change colour with the
// palette, so their ink cannot be a constant. This is whichever of black or white reads
// better on each, measured on the generated bitmaps themselves.

#include <pebble.h>

typedef struct {
  GColor link;
  GColor quiet;
  GColor battery;
} PaletteInk;

""")
        f.write("static const PaletteInk s_palette_ink[%d][2] = {\n" % len(PALETTES))
        for name in PALETTES:
            pair = [r for r in ink_rows if r[0] == name]
            light = next(r for r in pair if not r[1])
            darkr = next(r for r in pair if r[1])
            f.write("  { // %s\n" % name)
            for r in (light, darkr):
                f.write("    { .link = { .argb = %s }, "
                        ".quiet = { .argb = %s }, "
                        ".battery = { .argb = %s } },"
                        "  // %s  link %.2f  quiet %.2f  batt %.2f\n"
                        % (r[2], r[4], r[6], "dark" if r[1] else "light",
                           r[3], r[5], r[7]))
            f.write("  },\n")
        f.write("};\n")
    print(f"wrote {os.path.relpath(INK_HEADER)}")

    if warned:
        raise SystemExit("at least one variant exceeds 16 colours")


if __name__ == "__main__":
    main()
