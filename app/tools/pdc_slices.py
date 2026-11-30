#!/usr/bin/env python3
"""Cut the parking sensor picture into pieces the app can light one by one.

The source picture (mockup/source/parktronic.jpg) is the car from above with
coloured arcs in front and behind, on a light checkered background that is
part of the JPEG. This writes, into OUTPUT_DIR:
  car.png         the car on a transparent background
  seg-NN.png      every arc piece; the middle pieces are split in two so that
                  each end has 4 sensors (left corner, left middle, right
                  middle, right corner)
  off.png         all pieces in grey, for "parking sensors switched off"
  pieces.json     (and pieces.js for QML) where each piece goes, which end and sensor it belongs to,
                  and its level: 0 red (near), 1 orange, 2 green (far)
Coordinates are in the cropped picture's pixels (size in pieces.json).

Usage: pdc_slices.py SOURCE.jpg OUTPUT_DIR   (needs numpy and Pillow)
"""

import json
import os
import sys
from collections import deque

import numpy as np
from PIL import Image


def label(mask):
    h, w = mask.shape
    lab = np.zeros((h, w), np.int32)
    n = 0
    for y0, x0 in zip(*np.nonzero(mask)):
        if lab[y0, x0]:
            continue
        n += 1
        lab[y0, x0] = n
        q = deque([(y0, x0)])
        while q:
            y, x = q.popleft()
            for yy, xx in ((y + 1, x), (y - 1, x), (y, x + 1), (y, x - 1)):
                if 0 <= yy < h and 0 <= xx < w and mask[yy, xx] and not lab[yy, xx]:
                    lab[yy, xx] = n
                    q.append((yy, xx))
    return lab, n


def flood_from_border(passable):
    h, w = passable.shape
    seen = np.zeros((h, w), bool)
    q = deque()
    for y, x in [(y, x) for y in range(h) for x in (0, w - 1)] + [(y, x) for x in range(w) for y in (0, h - 1)]:
        if passable[y, x] and not seen[y, x]:
            seen[y, x] = True
            q.append((y, x))
    while q:
        y, x = q.popleft()
        for yy, xx in ((y + 1, x), (y - 1, x), (y, x + 1), (y, x - 1)):
            if 0 <= yy < h and 0 <= xx < w and passable[yy, xx] and not seen[yy, xx]:
                seen[yy, xx] = True
                q.append((yy, xx))
    return seen


def dilate(mask, r):
    out = mask.copy()
    for dy in range(-r, r + 1):
        for dx in range(-r, r + 1):
            out |= np.roll(np.roll(mask, dy, 0), dx, 1)
    return out


def main(src, outdir):
    im = np.asarray(Image.open(src).convert("RGB")).astype(int)
    h, w, _ = im.shape
    mx, mn = im.max(2), im.min(2)
    sat = mx - mn
    colored = (sat > 70) & (mx > 120)
    background = flood_from_border((sat < 40) & (mx > 160))

    lab, n = label(colored)
    counts = np.bincount(lab.ravel())
    cx_img = w / 2
    car_center = None

    # the car: what is neither background nor arcs, connected to the middle;
    # small red blobs at its rear are its tail lights
    pieces, tail = [], np.zeros((h, w), bool)
    for i in range(1, n + 1):
        if counts[i] < 200:
            continue
        ys, xs = np.nonzero(lab == i)
        pieces.append((i, xs.min(), xs.max(), ys.min(), ys.max(), im[ys, xs].mean(0)))
    car_mask = ~background & ~colored
    lab_car, _ = label(car_mask)
    mid = (h // 2, int(cx_img))
    car = lab_car == lab_car[mid]
    ys, xs = np.nonzero(car)
    car_box = (xs.min(), xs.max(), ys.min(), ys.max())
    car_center = (xs.min() + xs.max()) / 2
    arcs = []
    for i, x0, x1, y0, y1, rgb in pieces:
        inside = x0 >= car_box[0] and x1 <= car_box[1] and y0 >= car_box[2] and y1 <= car_box[3]
        if inside:
            tail |= lab == i
        else:
            arcs.append((i, x0, x1, y0, y1, rgb))
    car |= tail
    car_alpha = car.astype(float)

    # crop to everything, with a margin
    all_x = [car_box[0], car_box[1]] + [a[1] for a in arcs] + [a[2] for a in arcs]
    all_y = [car_box[2], car_box[3]] + [a[3] for a in arcs] + [a[4] for a in arcs]
    X0, X1, Y0, Y1 = min(all_x) - 6, max(all_x) + 7, min(all_y) - 6, max(all_y) + 7

    os.makedirs(outdir, exist_ok=True)
    rgba = np.zeros((h, w, 4), np.uint8)
    rgba[..., :3] = im
    rgba[..., 3] = (car_alpha * 255).astype(np.uint8)
    cb = (car_box[0], car_box[2], car_box[1] + 1, car_box[3] + 1)
    Image.fromarray(rgba).crop(cb).save(os.path.join(outdir, "car.png"), optimize=True)

    out = {"size": [int(X1 - X0), int(Y1 - Y0)],
           "car": {"file": "car.png", "x": int(cb[0] - X0), "y": int(cb[1] - Y0),
                   "w": int(cb[2] - cb[0]), "h": int(cb[3] - cb[1])},
           "pieces": []}
    off = np.zeros((Y1 - Y0, X1 - X0, 4), np.uint8)
    gap = 3
    for i, x0, x1, y0, y1, rgb in sorted(arcs, key=lambda a: (a[3] > car_center and 1 or 0, a[1])):
        r, g, b = rgb
        level = 2 if g > r else (0 if g < 100 else 1)
        end = "f" if (y0 + y1) / 2 < (car_box[2] + car_box[3]) / 2 else "r"
        mid_x = (x0 + x1) / 2
        area = dilate(lab == i, 2)
        alpha = np.clip((sat - 30) / 50.0, 0, 1) * area
        color = np.array(rgb, int)
        if x0 < car_center - 20 and x1 > car_center + 20:          # middle piece: split it
            parts = [(0, np.arange(w) <= car_center - gap), (1, np.arange(w) >= car_center + gap)]
            sensors = {0: 1, 1: 2}
        else:
            parts = [(0, np.ones(w, bool))]
            sensors = {0: 0 if mid_x < car_center else 3}
        for k, cols in parts:
            a = alpha * cols[None, :]
            ys, xs = np.nonzero(a > 0.02)
            if len(xs) == 0:
                continue
            bx0, bx1, by0, by1 = xs.min(), xs.max() + 1, ys.min(), ys.max() + 1
            piece = np.zeros((by1 - by0, bx1 - bx0, 4), np.uint8)
            sub = im[by0:by1, bx0:bx1]
            pa = a[by0:by1, bx0:bx1]
            # solid colour at the soft edge, so no light fringe from the old background
            px = np.where((pa < 0.98)[..., None], color, sub)
            piece[..., :3] = px
            piece[..., 3] = (pa * 255).astype(np.uint8)
            name = "seg-%02d.png" % len(out["pieces"])
            Image.fromarray(piece).save(os.path.join(outdir, name), optimize=True)
            out["pieces"].append({"file": name, "x": int(bx0 - X0), "y": int(by0 - Y0),
                                  "w": int(bx1 - bx0), "h": int(by1 - by0),
                                  "end": end, "sensor": sensors[k], "level": level})
            region = off[by0 - Y0:by1 - Y0, bx0 - X0:bx1 - X0]
            region[..., :3] = (46, 53, 63)
            region[..., 3] = np.maximum(region[..., 3], piece[..., 3])
    Image.fromarray(off).save(os.path.join(outdir, "off.png"), optimize=True)
    with open(os.path.join(outdir, "pieces.json"), "w") as f:
        json.dump(out, f, indent=1)
    with open(os.path.join(outdir, "pieces.js"), "w") as f:
        f.write(".pragma library\n// generated by app/tools/pdc_slices.py\nvar data = " + json.dumps(out) + ";\n")
    print(len(out["pieces"]), "pieces, size", out["size"])


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    main(sys.argv[1], sys.argv[2])
