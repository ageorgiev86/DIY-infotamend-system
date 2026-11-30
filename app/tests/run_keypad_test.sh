#!/bin/sh
# End-to-end test of the RT3 keypad UART link: a fake keypad on a pseudo
# terminal sends taps, holds and knob turns; the app's state is checked.
# Usage: run_keypad_test.sh BUILD_DIR OUTPUT_DIR
set -eu

BUILD=$1
OUT=$2
HERE=$(cd "$(dirname "$0")" && pwd)
PY=${PYTHON:-/usr/bin/python3}
mkdir -p "$OUT"
: > "$OUT/fake-keypad.log"
rm -f "$OUT/port"

"$PY" "$HERE/fake_keypad.py" "$OUT/port" "$OUT" "$OUT/fake-keypad.log" &
FAKE_PID=$!
trap 'kill $FAKE_PID 2>/dev/null || true' EXIT
while [ ! -s "$OUT/port" ]; do sleep 0.1; done

QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software \
timeout 60 "$BUILD/rt3ui" --phone mock --no-dsp --keypad "$(cat "$OUT/port")" --selftest "\
wait:600,touch:$OUT/garbage,wait:300,check:current=home,\
touch:$OUT/tel,wait:600,check:current=phone,\
touch:$OUT/menu2,wait:700,check:current=home,check:home.focusIndex=2,\
touch:$OUT/vol3,wait:400,check:volume=15,\
touch:$OUT/tel,wait:600,touch:$OUT/holdok,wait:1400,check:phonePairing=true,\
touch:$OUT/holddown,wait:1600,check:phoneScreen.focusIndex=4,shot:$OUT/keypad.png"
