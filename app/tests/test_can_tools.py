#!/usr/bin/env python3
"""Tests of can_record.py and can_analyze.py without a car or a CAN bus.

1. The analyzer on a made-up recording: a steering wheel button that flips a
   bit for a moment, a message that appears only in reverse, and a counter
   that changes all the time (must not be reported).
2. The recorder with a fake candump: frames and marks end up in the log.
"""

import os
import subprocess
import sys
import tempfile

TOOLS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools")
sys.path.insert(0, TOOLS)
import can_analyze  # noqa: E402


def made_up_log(path):
    lines = []
    t0 = 1000.0
    marks = {5.0: "Волан: сила на звука +", 10.0: "Включи на задна"}
    for i in range(150):                                  # 15 s, every 100 ms
        t = t0 + i * 0.1
        # 0x0F6: status with a counter in the last byte (noise)
        lines.append(f"({t:.6f}) can0 0F6#8E000000000000{i % 256:02X}")
        # 0x21F: steering wheel; byte 0 bit 3 set for 0.3 s after "volume +"
        wheel = 0x08 if 5.0 <= i * 0.1 < 5.3 else 0x00
        lines.append(f"({t + 0.01:.6f}) can0 21F#{wheel:02X}0000")
        # 0x3E5: only while in reverse
        if i * 0.1 >= 10.0:
            lines.append(f"({t + 0.02:.6f}) can0 3E5#01")
    for dt, text in marks.items():
        lines.append(f"# MARK {t0 + dt:.6f} {text}")
    lines.append(f"# MARK {t0:.6f} start")
    with open(path, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")


def test_analyzer(tmp):
    log = os.path.join(tmp, "made_up.log")
    made_up_log(log)
    frames, marks = can_analyze.parse(log)
    assert len(frames) == 150 * 2 + 50, len(frames)
    found = {}
    for t, text in marks:
        if text == "start":
            continue
        before = can_analyze.window(frames, t - 3, t)
        after = can_analyze.window(frames, t, t + 2)
        found[text] = can_analyze.changes(before, after)
    vol = found["Волан: сила на звука +"]
    assert len(vol) == 1, vol                                   # the counter in 0x0F6 is not reported
    cid, kind, details = vol[0]
    assert cid == 0x21F and kind == "промяна", vol
    assert "байт 0: беше 00 → 08 (бит 3)" in details, details
    rev = found["Включи на задна"]
    assert [(c, k) for c, k, _ in rev] == [(0x3E5, "ново")], rev
    print("analyzer: ok")


def test_recorder(tmp):
    fake = os.path.join(tmp, "fake_candump.py")
    with open(fake, "w") as f:
        f.write("import time, sys\n"
                "for i in range(40):\n"
                "    print(f'({time.time():.6f}) can0 21F#{i % 2:02X}0000', flush=True)\n"
                "    time.sleep(0.05)\n")
    plan = os.path.join(tmp, "plan.txt")
    with open(plan, "w", encoding="utf-8") as f:
        f.write("# comment\nпърво действие\n\nвторо действие\n")
    log = os.path.join(tmp, "rec.log")
    r = subprocess.run([sys.executable, "-I", os.path.join(TOOLS, "can_record.py"), log, "--plan", plan,
                        "--source", f"{sys.executable} -I {fake}", "--auto", "0.4"],
                       capture_output=True, text=True, timeout=30)
    assert r.returncode == 0, r.stderr
    lines = open(log, encoding="utf-8").read().splitlines()
    marks = [l.split(" ", 3)[3] for l in lines if l.startswith("# MARK")]
    assert marks == ["start", "първо действие", "второ действие", "end"], marks
    frames = [l for l in lines if l.startswith("(")]
    assert len(frames) >= 15, len(frames)
    assert all(can_analyze.FRAME.match(l) for l in frames)
    print("recorder: ok")


with tempfile.TemporaryDirectory() as tmp:
    test_analyzer(tmp)
    test_recorder(tmp)
print("can tools: ok")
