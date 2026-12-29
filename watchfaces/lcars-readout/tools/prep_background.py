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
DEST = os.path.join(IMAGES, "background.png")
DEST_DARK = os.path.join(IMAGES, "background_dark.png")

LEVELS = np.array([0, 85, 170, 255])

# Dark mode is a recolour of the finished light bitmap, not a second trip
# through the pipeline. By that point the fringe folding has already happened,
# so the dark variant is guaranteed to carry the same colour count and stays
# inside the 16-entry 4BitPalette budget without a second analysis.
#
# The ground and the ink swap. The LCARS shapes keep their colours, because
# light-on-black is what LCARS looked like in the first place — except the two
# darkest, which go murky against black:
#   #5555AA (pills, end caps)  3.27:1 -> 9.90:1
#   #000055 (accent)          ~1.30:1 -> 3.27:1
# Both targets are already in the palette, so the count does not move.
DARK_MAP = {
    (255, 255, 255): (0, 0, 0),
    (0, 0, 0): (255, 255, 255),
    (85, 85, 170): (170, 170, 255),
    (0, 0, 85): (85, 85, 170),
}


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


def to_dark(light):
    """Recolour per DARK_MAP.

    Builds the result from the source array rather than rewriting in place:
    white->black and black->white would otherwise overwrite each other, and the
    second rule would undo the first.
    """
    out = light.copy()
    for src, dst in DARK_MAP.items():
        out[(light == np.array(src)).all(-1)] = dst
    return out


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

    out = Image.fromarray(snapped, "RGB")
    out.save(DEST, optimize=True)

    dark = to_dark(snapped.astype(int)).astype(np.uint8)
    Image.fromarray(dark, "RGB").save(DEST_DARK, optimize=True)

    before = len(set(map(tuple, a.reshape(-1, 3))))
    after = len(set(map(tuple, snapped.reshape(-1, 3))))
    moved = int((snapped != a).any(-1).sum())
    dark_colours = len(set(map(tuple, dark.reshape(-1, 3))))
    print(f"wrote {os.path.relpath(DEST)}  ({os.path.getsize(DEST)} B)")
    print(f"wrote {os.path.relpath(DEST_DARK)}  "
          f"({os.path.getsize(DEST_DARK)} B, {dark_colours} colours)")
    print(f"  colours {before} -> {after}  "
          f"({len(drop)} rare colours folded into nearest)")
    print(f"  pixels shifted: {moved} ({100 * moved / (200 * 228):.1f}%)")
    for label, n in (("light", after), ("dark", dark_colours)):
        if n > 16:
            print(f"  WARNING: {label} has {n} colours; "
                  f"only <=16 fits 4BitPalette")


if __name__ == "__main__":
    main()
