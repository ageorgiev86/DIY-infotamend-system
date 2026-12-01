#!/usr/bin/env python3
"""Shows what changed on the CAN bus at each action marked by can_record.py.

For every mark it compares the frames of the 3 s before it with the 2 s
after it, and lists:
  - messages (IDs) that appear only after the action (sent on events);
  - bytes that take a value they did not have before, with the bits that
    flipped: steering wheel buttons, switches and settings look like this.
Bytes that change all the time anyway (counters, engine speed) are left out.

  python3 can_analyze.py rec.log                 report per action
  python3 can_analyze.py rec.log --ids           table of all IDs: count, period, data
  python3 can_analyze.py rec.log --after 1 --before 5
"""

import argparse
import re
import sys
from collections import Counter, defaultdict

FRAME = re.compile(r"^\((\d+\.\d+)\)\s+\S+\s+([0-9A-Fa-f]+)#([0-9A-Fa-f]*)$")
MARK = re.compile(r"^# MARK (\d+\.\d+) (.*)$")
NOISY = 4          # more distinct values than this in the "before" window: a counter or a measurement


def parse(path):
    frames, marks = [], []
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            line = line.strip()
            m = FRAME.match(line)
            if m:
                data = bytes.fromhex(m.group(3)) if len(m.group(3)) % 2 == 0 else b""
                frames.append((float(m.group(1)), int(m.group(2), 16), data))
                continue
            m = MARK.match(line)
            if m:
                marks.append((float(m.group(1)), m.group(2)))
    frames.sort()
    return frames, marks


def window(frames, start, end):
    by_id = defaultdict(list)
    for t, cid, data in frames:
        if start <= t < end:
            by_id[cid].append(data)
    return by_id


def changes(before, after):
    """[(id, kind, details)] for one action."""
    found = []
    for cid in sorted(after):
        if cid not in before:
            values = Counter(d.hex(" ").upper() for d in after[cid])
            found.append((cid, "ново", ", ".join(f"{v} ×{n}" for v, n in values.most_common(4))))
            continue
        width = max(len(d) for d in after[cid] + before[cid])
        lines = []
        for i in range(width):
            was = Counter(d[i] for d in before[cid] if len(d) > i)
            now = [d[i] for d in after[cid] if len(d) > i]
            if not was or len(was) > NOISY:
                continue
            new = sorted(set(now) - set(was))
            if not new:
                continue
            usual = was.most_common(1)[0][0]
            parts = []
            for v in new:
                bits = [b for b in range(8) if (v ^ usual) >> b & 1]
                parts.append(f"{v:02X} (бит {', '.join(map(str, bits))})")
            lines.append(f"байт {i}: беше {usual:02X} → {', '.join(parts)}")
        if lines:
            found.append((cid, "промяна", "; ".join(lines)))
    return found


def report(frames, marks, before_s, after_s):
    actions = [(t, text) for t, text in marks if text not in ("start", "end")]
    if not actions:
        print("Няма отметки в записа.")
        return
    for t, text in actions:
        before = window(frames, t - before_s, t)
        after = window(frames, t, t + after_s)
        print(f"\n=== {text}")
        found = changes(before, after)
        if not found:
            print("    нищо ново по шината")
        for cid, kind, details in found:
            print(f"    0x{cid:03X} {kind}: {details}")


def id_table(frames):
    by_id = defaultdict(list)
    for t, cid, data in frames:
        by_id[cid].append((t, data))
    print(f"{'ID':>6} {'брой':>6} {'период':>9}  {'дълж.':>5}  {'различни':>8}  последни данни")
    for cid in sorted(by_id):
        items = by_id[cid]
        gaps = [b[0] - a[0] for a, b in zip(items, items[1:])]
        period = f"{1000 * sorted(gaps)[len(gaps) // 2]:.0f} ms" if gaps else "—"
        distinct = len({d for _, d in items})
        print(f"0x{cid:03X} {len(items):>6} {period:>9}  {len(items[-1][1]):>5}  {distinct:>8}  {items[-1][1].hex(' ').upper()}")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("log")
    ap.add_argument("--ids", action="store_true")
    ap.add_argument("--before", type=float, default=3.0)
    ap.add_argument("--after", type=float, default=2.0)
    a = ap.parse_args()
    frames, marks = parse(a.log)
    print(f"{len(frames)} кадъра, {len({c for _, c, _ in frames})} различни съобщения, {len(marks)} отметки")
    if a.ids:
        id_table(frames)
    else:
        report(frames, marks, a.before, a.after)


if __name__ == "__main__":
    sys.exit(main())
