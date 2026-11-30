#!/usr/bin/env python3
"""Test of tools/tef_patch.py on a made-up header (not the real NXP patch)."""

import os
import subprocess
import sys
import tempfile

TOOL = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools", "tef_patch.py")

HEADER = """
// example only
static const unsigned char pPatchBytes[] PROGMEM = {
    0xF0, 0x00, 0x38, /* comment, 0x99 */ 0x16,
    255, 0x00
};
static const unsigned char pLutBytes[] = { 0x80, 0x00, 0x13 };
static const int unrelated[] = { 1000, 2 };
"""

with tempfile.TemporaryDirectory() as tmp:
    header = os.path.join(tmp, "patch.h")
    with open(header, "w") as f:
        f.write(HEADER)
    subprocess.run([sys.executable, "-I", TOOL, header, tmp], check=True)
    with open(os.path.join(tmp, "tef-patch.bin"), "rb") as f:
        assert f.read() == bytes([0xF0, 0x00, 0x38, 0x16, 0xFF, 0x00])
    with open(os.path.join(tmp, "tef-lut.bin"), "rb") as f:
        assert f.read() == bytes([0x80, 0x00, 0x13])

    with open(header, "w") as f:
        f.write("static const unsigned char pLutBytes[] = { 1 };")
    r = subprocess.run([sys.executable, "-I", TOOL, header, tmp], capture_output=True, text=True)
    assert r.returncode != 0 and "patch" in r.stderr, r.stderr
print("tef_patch: ok")
