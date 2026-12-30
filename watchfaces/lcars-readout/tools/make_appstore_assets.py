#!/usr/bin/env python3
"""Builds the Rebble appstore artwork into appstore/.

    python3 tools/make_appstore_assets.py

Sizes come from the portal's own template images, which state them on their
face: dev-portal.rebble.io/res/img/{largeicon,smallicon,newappbanner}.png are
576x576, 192x192 and 720x320. The banner is optional for watchfaces.

The icon is drawn rather than cropped from the watchface. Every crop of the
artwork that reads as LCARS also catches a word of UI text mid-letter, which
looks like a mistake at icon size. Drawing it keeps the same palette and the
same elbow while staying clean at 192px.
"""

import os

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "appstore")
FONT = os.path.join(HERE, "..", "resources", "fonts", "Antonio-Bold.ttf")
SHOTS = os.path.join(OUT, "screenshots")

# Straight from the Galaxy Class palette in prep_background.py.
ELBOW = (170, 85, 170)
RAIL_1 = (255, 170, 85)
RAIL_2 = (255, 85, 85)
RAIL_4 = (170, 0, 0)
BAR = (170, 170, 255)
GROUND = (255, 255, 255)
INK = (0, 0, 0)


def elbow(draw, box, leg, out_r, in_r, colour):
    """An LCARS elbow: a top-left L with both corners rounded.

    The inner corner is rounded by rounding the *empty* region's corner, which
    is the only way round that keeps both inner edges tangent to the arc.
    """
    x0, y0, x1, y1 = box
    draw.rounded_rectangle(box, out_r, fill=colour,
                           corners=(True, False, False, False))
    draw.rounded_rectangle((x0 + leg, y0 + leg, x1, y1), in_r, fill=GROUND,
                           corners=(True, False, False, False))


def icon(size):
    im = Image.new("RGB", (size, size), GROUND)
    d = ImageDraw.Draw(im)
    u = size / 576.0                      # drawn at 576, scaled by ratio

    def r(x0, y0, x1, y1, rad, colour):
        d.rounded_rectangle((int(x0 * u), int(y0 * u), int(x1 * u), int(y1 * u)),
                            int(rad * u), fill=colour)

    elbow(d, (int(40 * u), int(40 * u), int(536 * u), int(536 * u)),
          int(150 * u), int(150 * u), int(60 * u), ELBOW)

    # Bars in the open field the elbow brackets, never over it — the elbow's
    # legs end at x190 and y190, so everything else starts clear of both.
    r(250, 250, 536, 318, 34, BAR)
    r(250, 338, 450, 406, 34, RAIL_1)
    r(250, 426, 536, 494, 34, RAIL_2)
    return im


def banner():
    W, H = 720, 320
    im = Image.new("RGB", (W, H), GROUND)
    d = ImageDraw.Draw(im)

    # A narrow elbow as a frame on the left, so nothing is drawn over it.
    elbow(d, (24, 24, 150, 296), 46, 46, 20, ELBOW)
    d.rounded_rectangle((24, 222, 70, 256), 16, fill=RAIL_2)
    d.rounded_rectangle((24, 262, 70, 296), 16, fill=RAIL_4)

    f_title = ImageFont.truetype(FONT, 66)
    f_sub = ImageFont.truetype(FONT, 26)
    d.text((176, 46), "LCARS", font=f_title, fill=INK)
    d.text((176, 112), "READOUT", font=f_title, fill=INK)
    d.rounded_rectangle((176, 190, 420, 216), 13, fill=BAR)
    # Says what it shows rather than what it alludes to.
    d.text((176, 236), "TIME  WEATHER  HEALTH", font=f_sub, fill=INK)
    d.text((176, 268), "PEBBLE TIME 2", font=f_sub, fill=INK)

    shot = os.path.join(SHOTS, "emery-1-galaxy-class.png")
    if os.path.exists(shot):
        s = Image.open(shot).convert("RGB")
        x, y = W - s.width - 40, (H - s.height) // 2
        d.rectangle((x - 1, y - 1, x + s.width, y + s.height), outline=INK)
        im.paste(s, (x, y))
    return im


def main():
    os.makedirs(OUT, exist_ok=True)
    for size, name in ((576, "largeicon.png"), (192, "smallicon.png")):
        # Drawn at 4x and reduced, so the arcs are smooth at both sizes.
        im = icon(size * 4).resize((size, size), Image.LANCZOS)
        im.save(os.path.join(OUT, name))
        print(f"wrote appstore/{name:16} {size}x{size}")
    b = banner()
    b.save(os.path.join(OUT, "banner.png"))
    print(f"wrote appstore/{'banner.png':16} {b.width}x{b.height}")


if __name__ == "__main__":
    main()
