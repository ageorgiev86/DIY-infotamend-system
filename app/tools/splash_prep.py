#!/usr/bin/env python3
"""Turns a start-up picture (logo on a black background, JPG or PNG) into an animation.

The picture is cut into layers by brightness:
  - long thin shapes that cross the picture (lines, swooshes): "lines" layers,
    the ones above the middle and the ones below it separately;
  - the rest, the logo, grouped into pieces: a shape on its own (each chevron)
    or a row of small shapes close together (the letters of a word).
Every layer keeps its light as transparency, so on black they add up exactly
to the original picture. On top come a few frames of a light glint that runs
across the logo.

Out of that it writes:
  - the plymouth theme (rt3.plymouth, rt3.script and the images) that plays
    the animation while Linux starts;
  - splash.json and the same images for the app (--splash DIRECTORY), which
    shows the finished picture at start and plays the animation when the
    ignition comes back on.

  python3 splash_prep.py picture.jpg OUTDIR [--preview preview.gif]
"""

import argparse
import json
import math
import os
import sys
from collections import deque

import numpy as np
from PIL import Image

THRESHOLD = 40          # brighter than this (0-255) is part of a shape
WIDE = 0.4              # shapes wider than this share of the picture are "lines"
MIN_PIECE = 200         # smaller shapes are left in the lines layers (noise, JPEG blocks)
GLINT_FRAMES = 24

# animation, in seconds: (layer kind/index, start, length, move in source pixels)
LINES_IN = (0.0, 1.6, 80)        # lines fade in and slide in from the sides
PIECE_IN = (0.7, 0.9, 30)        # each logo piece fades in, rising; bottom piece first
PIECE_STEP = 0.35
GLINT_FIRST = 0.5                # after the last piece, then every GLINT_EVERY
GLINT_LENGTH = 0.8
GLINT_EVERY = 3.5


def components(mask):
    """[(pixel count, ys, xs)] of 8-connected regions."""
    h, w = mask.shape
    seen = np.zeros_like(mask, dtype=bool)
    out = []
    for y, x in zip(*np.nonzero(mask)):
        if seen[y, x]:
            continue
        seen[y, x] = True
        q = deque([(y, x)])
        ys, xs = [], []
        while q:
            cy, cx = q.popleft()
            ys.append(cy)
            xs.append(cx)
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    yy, xx = cy + dy, cx + dx
                    if 0 <= yy < h and 0 <= xx < w and mask[yy, xx] and not seen[yy, xx]:
                        seen[yy, xx] = True
                        q.append((yy, xx))
        out.append((len(ys), np.array(ys), np.array(xs)))
    return out


def group_pieces(comps):
    """Logo shapes into pieces: shapes on the same row and close together are one piece."""
    boxes = [[xs.min(), ys.min(), xs.max(), ys.max(), [i]] for i, (_, ys, xs) in enumerate(comps)]
    merged = True
    while merged:
        merged = False
        for a in range(len(boxes)):
            for b in range(a + 1, len(boxes)):
                A, B = boxes[a], boxes[b]
                overlap = min(A[3], B[3]) - max(A[1], B[1])
                smaller = min(A[3] - A[1], B[3] - B[1]) + 1
                gap = max(A[0], B[0]) - min(A[2], B[2])
                if overlap > 0.6 * smaller and gap < 40:
                    boxes[a] = [min(A[0], B[0]), min(A[1], B[1]), max(A[2], B[2]), max(A[3], B[3]), A[4] + B[4]]
                    del boxes[b]
                    merged = True
                    break
            if merged:
                break
    return [b[4] for b in boxes]


def nearest_label(seeds, area):
    """Grow the labelled seed pixels into `area` (dilation), so that the dim edges
    of each shape go with it. seeds: int array, 0 = none."""
    lab = seeds.copy()
    for _ in range(12):
        todo = area & (lab == 0)
        if not todo.any():
            break
        grown = lab.copy()
        for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1), (-1, -1), (-1, 1), (1, -1), (1, 1)):
            shifted = np.roll(np.roll(lab, dy, 0), dx, 1)
            take = todo & (grown == 0) & (shifted > 0)
            grown[take] = shifted[take]
        lab = grown
    return lab


def layer_image(rgb, mask):
    """RGBA where the light is the transparency: over black it gives back rgb."""
    a = rgb.max(axis=2) * mask
    alpha = np.clip(a, 0, 255).astype(np.float64)
    safe = np.where(alpha > 0, alpha, 1)[..., None]
    color = np.clip(rgb * 255.0 / safe, 0, 255)
    out = np.dstack([color, alpha]).astype(np.uint8)
    out[alpha == 0] = 0
    return out


def crop(rgba):
    ys, xs = np.nonzero(rgba[..., 3])
    if len(ys) == 0:
        return None, (0, 0)
    y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
    return rgba[y0:y1, x0:x1], (int(x0), int(y0))


def prepare(src, outdir):
    img = Image.open(src).convert("RGB")
    rgb = np.asarray(img).astype(np.float64)
    h, w, _ = rgb.shape
    lum = rgb.max(axis=2)
    comps = components(lum > THRESHOLD)

    logo = [c for c in comps if c[0] >= MIN_PIECE and (c[2].max() - c[2].min()) < WIDE * w]
    pieces = group_pieces(logo)

    # seeds: logo pieces 1..N; everything else bright enough is "lines"
    seeds = np.zeros((h, w), int)
    for n, members in enumerate(pieces, 1):
        for i in members:
            _, ys, xs = logo[i]
            seeds[ys, xs] = n
    if pieces:
        ys = np.concatenate([logo[i][1] for m in pieces for i in m])
        xs = np.concatenate([logo[i][2] for m in pieces for i in m])
        box = (max(xs.min() - 8, 0), max(ys.min() - 8, 0), min(xs.max() + 9, w), min(ys.max() + 9, h))
    else:
        box = (0, 0, 0, 0)
    in_box = np.zeros((h, w), bool)
    in_box[box[1]:box[3], box[0]:box[2]] = True
    lit = lum > 2
    lab = nearest_label(seeds, in_box & lit)

    os.makedirs(outdir, exist_ok=True)
    layers = []

    def save(name, rgba, kind, order):
        part, (x, y) = crop(rgba)
        if part is None:
            return
        Image.fromarray(part, "RGBA").save(os.path.join(outdir, name), optimize=True)
        layers.append({"file": name, "kind": kind, "order": order, "x": x, "y": y,
                       "w": int(part.shape[1]), "h": int(part.shape[0])})

    rest = (lab == 0).astype(np.float64)
    top = rest.copy(); top[h // 2:] = 0
    bottom = rest.copy(); bottom[:h // 2] = 0
    save("lines-top.png", layer_image(rgb, top), "lines", 0)
    save("lines-bottom.png", layer_image(rgb, bottom), "lines", 1)

    # the emblem first, from the bottom up; words (many small shapes) last
    centers = []
    for n in range(1, len(pieces) + 1):
        ys, _ = np.nonzero(lab == n)
        centers.append((len(pieces[n - 1]) > 2, -ys.mean() if len(ys) else 0, n))
    for order, (_, _, n) in enumerate(sorted(centers)):
        save(f"piece{order}.png", layer_image(rgb, (lab == n).astype(np.float64)), "piece", order)

    # the whole logo on its own, for the top bar of the app
    if pieces:
        whole = layer_image(rgb, (lab > 0).astype(np.float64))
        part, _ = crop(whole)
        if part is not None:
            Image.fromarray(part, "RGBA").save(os.path.join(outdir, "logo.png"), optimize=True)

    # glint: a soft diagonal band of light over the logo, only where the logo is
    glint = []
    if pieces:
        bx0, by0, bx1, by1 = box
        sub = rgb[by0:by1, bx0:bx1]
        shape = np.clip((sub.max(axis=2) - 20) / 120.0, 0, 1) * (lab[by0:by1, bx0:bx1] > 0)
        gh, gw = shape.shape
        yy, xx = np.mgrid[0:gh, 0:gw]
        diag = xx + 0.5 * yy
        span = gw + 0.5 * gh
        for f in range(GLINT_FRAMES):
            centre = -60 + (span + 120) * f / (GLINT_FRAMES - 1)
            band = np.exp(-((diag - centre) / 22.0) ** 2)
            a = np.clip(band * shape * 200, 0, 255).astype(np.uint8)
            frame = np.dstack([np.full_like(a, 255)] * 3 + [a])
            name = f"glint{f:02d}.png"
            Image.fromarray(frame, "RGBA").save(os.path.join(outdir, name), optimize=True)
            glint.append(name)
        glint_box = {"x": int(bx0), "y": int(by0), "w": int(gw), "h": int(gh)}
    else:
        glint_box = None

    n_pieces = sum(1 for l in layers if l["kind"] == "piece")
    timing = {
        "lines": {"start": LINES_IN[0], "length": LINES_IN[1], "move": LINES_IN[2]},
        "piece": {"start": PIECE_IN[0], "length": PIECE_IN[1], "move": PIECE_IN[2], "step": PIECE_STEP},
        "glint": {"start": PIECE_IN[0] + PIECE_STEP * max(n_pieces - 1, 0) + PIECE_IN[1] + GLINT_FIRST,
                  "length": GLINT_LENGTH, "every": GLINT_EVERY},
    }
    spec = {"width": w, "height": h, "layers": layers, "glint": glint, "glintBox": glint_box, "timing": timing}
    with open(os.path.join(outdir, "splash.json"), "w") as f:
        json.dump(spec, f, indent=1)
    img.save(os.path.join(outdir, "splash.png"))
    write_plymouth(spec, outdir)
    return spec


def write_plymouth(spec, outdir):
    t = spec["timing"]
    lines = [
        "# Made by app/tools/splash_prep.py: the start-up picture, put together layer by layer.",
        "# The picture fills the screen (cut at the edges if the shape differs), as in the app.",
        "Window.SetBackgroundTopColor(0, 0, 0);",
        "Window.SetBackgroundBottomColor(0, 0, 0);",
        f"src_w = {spec['width']}; src_h = {spec['height']};",
        "scale = Math.Max(Window.GetWidth() / src_w, Window.GetHeight() / src_h);",
        "off_x = Window.GetX() + (Window.GetWidth() - src_w * scale) / 2;",
        "off_y = Window.GetY() + (Window.GetHeight() - src_h * scale) / 2;",
        "",
        "fun place(file, x, y, w, h) {",
        "    s = Sprite(Image(file).Scale(Math.Int(w * scale + 0.5), Math.Int(h * scale + 0.5)));",
        "    s.SetOpacity(0);",
        "    s.x0 = off_x + x * scale; s.y0 = off_y + y * scale;",
        "    s.SetX(s.x0); s.SetY(s.y0);",
        "    return s;",
        "}",
        "",
        "# 0..1 between start and start + length, eased",
        "fun ease(now, start, length) {",
        "    p = (now - start) / length;",
        "    if (p < 0) p = 0;",
        "    if (p > 1) p = 1;",
        "    return 1 - (1 - p) * (1 - p) * (1 - p);",
        "}",
        "",
    ]
    lines_l = [l for l in spec["layers"] if l["kind"] == "lines"]
    pieces = [l for l in spec["layers"] if l["kind"] == "piece"]
    for i, l in enumerate(lines_l):
        lines.append(f"line[{i}] = place(\"{l['file']}\", {l['x']}, {l['y']}, {l['w']}, {l['h']});")
        lines.append(f"line[{i}].dir = {-1 if l['order'] == 0 else 1};")
    for i, l in enumerate(pieces):
        lines.append(f"piece[{i}] = place(\"{l['file']}\", {l['x']}, {l['y']}, {l['w']}, {l['h']});")
    if spec["glint"]:
        g = spec["glintBox"]
        for i, name in enumerate(spec["glint"]):
            lines.append(f"glint[{i}] = Image(\"{name}\").Scale(Math.Int({g['w']} * scale + 0.5), Math.Int({g['h']} * scale + 0.5));")
        lines += [
            "shine = Sprite(glint[0]);",
            "shine.SetOpacity(0);",
            "shine.SetZ(10);",
            f"shine.SetX(off_x + {g['x']} * scale); shine.SetY(off_y + {g['y']} * scale);",
        ]
    lines += [
        "",
        "frame = 0;",
        "fun refresh() {",
        "    now = frame / 50;     # plymouth calls this 50 times a second",
        "    frame++;",
        f"    for (i = 0; i < {len(lines_l)}; i++) {{",
        f"        k = ease(now, {t['lines']['start']}, {t['lines']['length']});",
        "        line[i].SetOpacity(k);",
        f"        line[i].SetX(line[i].x0 + line[i].dir * (1 - k) * {t['lines']['move']} * scale);",
        "    }",
        f"    for (i = 0; i < {len(pieces)}; i++) {{",
        f"        k = ease(now, {t['piece']['start']} + i * {t['piece']['step']}, {t['piece']['length']});",
        "        piece[i].SetOpacity(k);",
        f"        piece[i].SetY(piece[i].y0 + (1 - k) * {t['piece']['move']} * scale);",
        "    }",
    ]
    if spec["glint"]:
        n = len(spec["glint"])
        lines += [
            f"    g = now - {t['glint']['start']};",
            "    if (g >= 0) {",
            f"        g = g - Math.Int(g / {t['glint']['every']}) * {t['glint']['every']};",
            f"        if (g < {t['glint']['length']}) {{",
            f"            shine.SetImage(glint[Math.Int(g / {t['glint']['length']} * {n})]);",
            "            shine.SetOpacity(1);",
            "        } else {",
            "            shine.SetOpacity(0);",
            "        }",
            "    }",
        ]
    lines += ["}", "Plymouth.SetRefreshFunction(refresh);", ""]
    with open(os.path.join(outdir, "rt3.script"), "w") as f:
        f.write("\n".join(lines))


def render(spec, outdir, now, size):
    """The picture at time `now`, as plymouth and the app draw it (for the preview)."""
    W, H = size
    scale = max(W / spec["width"], H / spec["height"])
    ox = (W - spec["width"] * scale) / 2
    oy = (H - spec["height"] * scale) / 2
    canvas = Image.new("RGBA", size, (0, 0, 0, 255))

    def ease(start, length):
        p = min(max((now - start) / length, 0), 1)
        return 1 - (1 - p) ** 3

    def paste(file, x, y, w, h, opacity, dx=0.0, dy=0.0):
        if opacity <= 0:
            return
        im = Image.open(os.path.join(outdir, file)).resize((max(1, round(w * scale)), max(1, round(h * scale))))
        if opacity < 1:
            a = np.asarray(im).copy()
            a[..., 3] = (a[..., 3] * opacity).astype(np.uint8)
            im = Image.fromarray(a, "RGBA")
        canvas.alpha_composite(im, (round(ox + (x + dx) * scale), round(oy + (y + dy) * scale)))

    t = spec["timing"]
    for l in spec["layers"]:
        if l["kind"] == "lines":
            k = ease(t["lines"]["start"], t["lines"]["length"])
            d = -1 if l["order"] == 0 else 1
            paste(l["file"], l["x"], l["y"], l["w"], l["h"], k, dx=d * (1 - k) * t["lines"]["move"])
        else:
            k = ease(t["piece"]["start"] + l["order"] * t["piece"]["step"], t["piece"]["length"])
            paste(l["file"], l["x"], l["y"], l["w"], l["h"], k, dy=(1 - k) * t["piece"]["move"])
    if spec["glint"]:
        g = now - t["glint"]["start"]
        if g >= 0:
            g = math.fmod(g, t["glint"]["every"])
            if g < t["glint"]["length"]:
                b = spec["glintBox"]
                name = spec["glint"][int(g / t["glint"]["length"] * len(spec["glint"]))]
                paste(name, b["x"], b["y"], b["w"], b["h"], 1)
    return canvas.convert("RGB")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("picture")
    ap.add_argument("outdir")
    ap.add_argument("--preview", help="also write an animated GIF of the first seconds")
    ap.add_argument("--preview-size", default="800x480")
    a = ap.parse_args()
    spec = prepare(a.picture, a.outdir)
    kinds = [l["kind"] for l in spec["layers"]]
    print(f"{a.picture}: {spec['width']}x{spec['height']}, {kinds.count('lines')} line layers, "
          f"{kinds.count('piece')} logo pieces, {len(spec['glint'])} glint frames -> {a.outdir}")
    if a.preview:
        size = tuple(int(v) for v in a.preview_size.split("x"))
        end = spec["timing"]["glint"]["start"] + spec["timing"]["glint"]["length"] + 0.6
        frames = [render(spec, a.outdir, i / 25, size) for i in range(int(end * 25))]
        frames[0].save(a.preview, save_all=True, append_images=frames[1:], duration=40, loop=0)
        print(f"preview: {a.preview}")


if __name__ == "__main__":
    sys.exit(main())
