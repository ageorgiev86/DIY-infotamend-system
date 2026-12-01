#!/usr/bin/env python3
"""Make the parking sensor car picture from mockup/source/c5-top.png.

The photo is the black Citroen C5 from above, front to the left, on a black
background with drawn sensor arcs at the corners. This keeps only the car:
everything outside an outline drawn round the car (the arcs and their glow)
is removed, coloured glow on the car is turned grey (tail lights stay red),
and the picture is made transparent by brightness, so the black car sits on
any dark screen background. It is turned front-up and scaled to 300 px wide.
The arcs themselves are drawn by the app (PdcView.qml).

The outline coordinates below fit this photo only.
Usage: pdc_car.py SOURCE.png OUTPUT.png   (needs numpy and Pillow)
"""

import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter


def main(src, dst):
    photo = Image.open(src).convert("RGB")
    im = np.asarray(photo).astype(float)
    h, w, _ = im.shape

    outline = Image.new("L", (w, h), 0)
    d = ImageDraw.Draw(outline)
    d.rectangle((300, 245, 1250, 750), fill=255)
    d.ellipse((112, 248, 560, 752), fill=255)        # front, rounded
    d.ellipse((1000, 252, 1422, 748), fill=255)      # rear
    d.polygon([(540, 265), (560, 210), (600, 205), (610, 265)], fill=255)   # mirrors
    d.polygon([(540, 735), (560, 790), (600, 795), (610, 735)], fill=255)
    inside = np.asarray(outline) > 0

    mx, mn = im.max(2), im.min(2)
    tail = np.zeros((h, w), bool)
    tail[255:315, 1250:1380] = True
    tail[685:745, 1250:1380] = True
    tint = (mx - mn > 35) & ~tail
    out = im.copy()
    out[tint] = mn[tint][:, None]
    out[~inside] = 0

    soft = np.asarray(outline.filter(ImageFilter.GaussianBlur(3))).astype(float) / 255
    lum = out.max(2)
    cover = np.clip(lum / 45.0, 0, 1)
    rgb = np.clip(out / np.maximum(cover, 0.01)[..., None], 0, 255)
    rgba = np.dstack([rgb, cover * soft * 255]).astype(np.uint8)

    ys, xs = np.nonzero(inside)
    car = Image.fromarray(rgba).crop((xs.min(), ys.min(), xs.max() + 1, ys.max() + 1)).rotate(-90, expand=True)
    car = car.resize((300, round(car.height * 300 / car.width)), Image.LANCZOS)
    car.save(dst, optimize=True)
    print(dst, car.size)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    main(sys.argv[1], sys.argv[2])
