#!/usr/bin/env python3
"""Extract the TEF6686 firmware patch and its look-up table from a C/C++ header.

NXP's patch is usually passed around as a header with two byte arrays, one
whose name contains "Patch" and one whose name contains "Lut", for example
    static const unsigned char pPatchBytes[] = { 0xF0, 0x00, ... };
    static const unsigned char pLutBytes[] = { 0x80, 0x00, ... };
This writes them as tef-patch.bin and tef-lut.bin for rt3ui
(--radio-patch, --radio-lut). The patch is NXP's, not part of this project.

Usage: tef_patch.py HEADER [OUTPUT_DIR]
"""

import os
import re
import sys

ARRAY = re.compile(r"(\w+)\s*\[[^\]]*\]\s*(?:PROGMEM\s*)?=\s*\{([^}]*)\}", re.S)
NUMBER = re.compile(r"0[xX][0-9a-fA-F]+|\d+")


def arrays(text):
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    text = re.sub(r"//[^\n]*", "", text)
    found = {}
    for name, body in ARRAY.findall(text):
        values = [int(n, 0) for n in NUMBER.findall(body)]
        if values and all(0 <= v <= 255 for v in values):
            found[name] = bytes(values)
    return found


def pick(found, word):
    names = [n for n in found if word in n.lower()]
    if len(names) != 1:
        raise SystemExit(f"expected one array with '{word}' in its name, found: {names or 'none'}")
    return names[0]


def main(argv):
    if len(argv) < 2:
        raise SystemExit(__doc__)
    out = argv[2] if len(argv) > 2 else "."
    with open(argv[1], encoding="utf-8", errors="replace") as f:
        found = arrays(f.read())
    patch, lut = pick(found, "patch"), pick(found, "lut")
    os.makedirs(out, exist_ok=True)
    for name, file in ((patch, "tef-patch.bin"), (lut, "tef-lut.bin")):
        with open(os.path.join(out, file), "wb") as f:
            f.write(found[name])
        print(f"{file}: {len(found[name])} bytes from {name}")


if __name__ == "__main__":
    main(sys.argv)
