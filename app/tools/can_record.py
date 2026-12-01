#!/usr/bin/env python3
"""Records the car's CAN bus and marks the moments you do something.

Runs on the Raspberry Pi with the CAN module (MCP2515) in LISTEN-ONLY mode:
nothing is ever sent on the bus, not even acknowledgements, so the car is
not disturbed and can still go to sleep.

It reads the bus through `candump`, writes every frame to a log file, and
walks you through a plan of actions (steering wheel buttons, lights, the
RT3's settings...). After each action press Enter: the moment is written to
the log as a mark. can_analyze.py then shows what changed at each mark.

  python3 can_record.py --setup 125000        bring can0 up, listen-only (needs sudo)
  python3 can_record.py --detect              find the bus speed (listen-only)
  python3 can_record.py rec.log               record with the default plan
  python3 can_record.py rec.log --plan my.txt your own list of actions
  python3 can_record.py rec.log --free        no plan: type what you did, Enter

Log format: candump -L lines, "(time) can0 ID#DATA", and marks as
"# MARK time text".
"""

import argparse
import os
import subprocess
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_PLAN = os.path.join(HERE, "can_plan_c5.txt")


def sh(cmd):
    return subprocess.run(cmd, shell=True, capture_output=True, text=True)


def setup(bitrate, iface):
    """can0 up at the bit rate, listen-only."""
    sh(f"sudo ip link set {iface} down")
    r = sh(f"sudo ip link set {iface} up type can bitrate {bitrate} listen-only on restart-ms 100")
    if r.returncode:
        sys.exit(f"could not bring {iface} up: {r.stderr.strip()}\n"
                 "Is the overlay in /boot/firmware/config.txt? (docs/can-sniffing.md)")
    print(f"{iface}: {bitrate} bit/s, listen-only")


def detect(iface, seconds=3):
    """Tries the usual car bit rates; the right one gives frames and no errors."""
    best = None
    for rate in (125000, 250000, 500000, 100000, 50000):
        setup(rate, iface)
        r = subprocess.run(["timeout", str(seconds), "candump", "-e", "-L", iface],
                           capture_output=True, text=True)
        lines = r.stdout.splitlines()
        errors = sum(1 for l in lines if "ERRORFRAME" in l or "#2000" in l)
        frames = len(lines) - errors
        print(f"  {rate:>6} bit/s: {frames} frames, {errors} errors")
        if frames > 0 and errors == 0 and (best is None or frames > best[1]):
            best = (rate, frames)
    if best:
        setup(best[0], iface)
        print(f"bus speed: {best[0]} bit/s")
    else:
        print("no clean traffic at any speed: is the ignition on, and CAN-H/CAN-L the right way round?")


def load_plan(path):
    steps = []
    with open(path, encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if line and not line.startswith("#"):
                steps.append(line)
    return steps


def record(log_path, source, plan, auto, free):
    out = open(log_path, "a", encoding="utf-8")
    lock = threading.Lock()
    frames = [0]

    def write(line):
        with lock:
            out.write(line + "\n")
            out.flush()

    def mark(text):
        write(f"# MARK {time.time():.6f} {text}")

    proc = subprocess.Popen(source, shell=True, stdout=subprocess.PIPE, text=True, bufsize=1)

    def pump():
        for line in proc.stdout:
            line = line.strip()
            if line.startswith("("):
                frames[0] += 1
                write(line)
    t = threading.Thread(target=pump, daemon=True)
    t.start()

    mark("start")
    try:
        if free:
            print("Do something, then type what it was and press Enter. Empty line + Enter: stop.")
            while True:
                text = input("> ").strip()
                if not text:
                    break
                mark(text)
        else:
            for i, step in enumerate(plan, 1):
                if auto:
                    time.sleep(auto)
                else:
                    input(f"[{i}/{len(plan)}] {step}\n    направи го и натисни Enter (Ctrl+C: край) ")
                mark(step)
                print(f"    записано ({frames[0]} кадъра досега)")
            if auto:
                time.sleep(auto)
    except (KeyboardInterrupt, EOFError):
        print()
    mark("end")
    proc.terminate()
    t.join(timeout=2)
    out.close()
    print(f"{frames[0]} frames in {log_path}")
    print(f"next:  python3 {os.path.join(HERE, 'can_analyze.py')} {log_path}")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("log", nargs="?")
    ap.add_argument("--iface", default="can0")
    ap.add_argument("--setup", type=int, metavar="BITRATE")
    ap.add_argument("--detect", action="store_true")
    ap.add_argument("--plan", default=DEFAULT_PLAN)
    ap.add_argument("--free", action="store_true")
    ap.add_argument("--source", help="command printing candump -L lines (default: candump -L IFACE)")
    ap.add_argument("--auto", type=float, help=argparse.SUPPRESS)      # tests: mark a step every N seconds
    a = ap.parse_args()
    if a.setup:
        setup(a.setup, a.iface)
        return
    if a.detect:
        detect(a.iface)
        return
    if not a.log:
        ap.error("give a log file name")
    source = a.source or f"candump -L {a.iface}"
    plan = [] if a.free else load_plan(a.plan)
    record(a.log, source, plan, a.auto, a.free)


if __name__ == "__main__":
    main()
