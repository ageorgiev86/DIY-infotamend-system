#!/usr/bin/env python3
"""Test of splash_prep.py on a made-up start-up picture: two red lines across it,
an emblem of two separate shapes and a word of small letters under it.

Checks that it finds 2 line layers and 3 logo pieces (emblem bottom, emblem top,
word last), that the layers put back together give the picture, and that the
plymouth script and splash.json are written.
"""

import json
import os
import sys
import tempfile

import numpy as np
from PIL import Image, ImageDraw

TOOLS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools")
sys.path.insert(0, TOOLS)
import splash_prep  # noqa: E402

with tempfile.TemporaryDirectory() as tmp:
    pic = os.path.join(tmp, "pic.png")
    im = Image.new("RGB", (640, 400), "black")
    d = ImageDraw.Draw(im)
    d.line([(10, 60), (630, 110)], fill=(200, 20, 30), width=3)
    d.line([(10, 340), (630, 300)], fill=(200, 20, 30), width=3)
    d.polygon([(280, 170), (320, 140), (360, 170), (320, 155)], fill=(220, 220, 220))   # top shape
    d.polygon([(280, 200), (320, 170), (360, 200), (320, 185)], fill=(220, 220, 220))   # bottom shape
    for i in range(5):                                                                   # a word
        d.rectangle([270 + i * 22, 220, 284 + i * 22, 236], fill=(200, 30, 50))
    im.save(pic)

    out = os.path.join(tmp, "out")
    spec = splash_prep.prepare(pic, out)
    kinds = [l["kind"] for l in spec["layers"]]
    assert kinds.count("lines") == 2, kinds
    pieces = sorted((l for l in spec["layers"] if l["kind"] == "piece"), key=lambda l: l["order"])
    assert len(pieces) == 3, pieces
    assert [p["y"] < 210 for p in pieces] == [True, True, False], pieces       # the word comes last
    assert pieces[0]["y"] > pieces[1]["y"], pieces                             # bottom shape before top shape
    assert len(spec["glint"]) == splash_prep.GLINT_FRAMES

    end = spec["timing"]["glint"]["start"] - 0.05
    back = np.asarray(splash_prep.render(spec, out, end, (640, 400))).astype(int)
    diff = np.abs(back - np.asarray(im).astype(int))
    assert diff.max() <= 2, diff.max()

    for f in ("rt3.script", "splash.json", "splash.png"):
        assert os.path.exists(os.path.join(out, f)), f
    script = open(os.path.join(out, "rt3.script")).read()
    assert "Plymouth.SetRefreshFunction(refresh);" in script
    assert script.count("piece[") >= 3 and script.count("line[") >= 2
    json.load(open(os.path.join(out, "splash.json")))
print("splash prep: ok")
