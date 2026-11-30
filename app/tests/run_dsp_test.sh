#!/bin/sh
# End-to-end test of the sound settings: the Sound screen drives a fake
# CamillaDSP with 4 outputs, then the resulting config, volume and mute
# are checked.
# Usage: run_dsp_test.sh BUILD_DIR OUTPUT_DIR
# Needs: Python 3 with python3-websockets.
set -eu

BUILD=$1
OUT=$2
HERE=$(cd "$(dirname "$0")" && pwd)
PY=${PYTHON:-/usr/bin/python3}
PORT=12345
mkdir -p "$OUT"
: > "$OUT/fake-dsp.log"

"$PY" "$HERE/fake_camilladsp.py" $PORT 4 "$OUT/dsp-state.json" "$OUT/fake-dsp.log" &
FAKE_PID=$!
trap 'kill $FAKE_PID 2>/dev/null || true' EXIT
sleep 1

# Sound screen: Bass preset, 250 Hz +2 dB; balance 3 right, fader 2 rear;
# loudness level high; volume 12 -> 15 and muted.
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software \
timeout 60 "$BUILD/rt3ui" --phone mock --dsp-url ws://127.0.0.1:$PORT --selftest "\
wait:800,Eq,Digit2,Right,Right,Right,Up,Up,shot:$OUT/d1-eq.png,\
Eq,Right,Right,Right,Down,Down,shot:$OUT/d2-balance.png,\
Eq,Down,Right,shot:$OUT/d3-loudness.png,\
VolUp,VolUp,VolUp,VolPress,wait:500" 2>&1 | grep -v "qt.qpa\|XDG\|saved" || true

"$PY" - "$OUT/dsp-state.json" <<'EOF'
import json, sys
s = json.load(open(sys.argv[1]))
c = s["config"]
f = c["filters"]
def gain(name): return f[name]["parameters"]["gain"]
checks = [
    ("configs were accepted", s["configs"] > 0),
    ("31 Hz from the Bass preset = 6 dB", gain("eq_31") == 6),
    ("250 Hz = Bass 2 dB + 2 dB", gain("eq_250") == 4),
    ("loudness high = 11 dB", f["loudness"]["parameters"]["high_boost"] == 11),
    ("2 -> 4 channel mixer", c["mixers"]["to_outputs"]["channels"] == {"in": 2, "out": 4}),
    ("front left: balance right 3 and fader rear 2 = -5.04 dB", abs(gain("level_0") - -5.04) < 0.01),
    ("front right: fader rear 2 = -1.94 dB", abs(gain("level_1") - -1.94) < 0.01),
    ("rear left: balance right 3 = -3.1 dB", abs(gain("level_2") - -3.1) < 0.01),
    ("rear right untouched", gain("level_3") == 0),
    ("volume step 15 = -30 dB", abs(s["volume"] - -30.0) < 0.01),
    ("muted", s["mute"] is True),
]
failed = [name for name, ok in checks if not ok]
for name, ok in checks:
    print(("ok   " if ok else "FAIL ") + name)
sys.exit(1 if failed else 0)
EOF
