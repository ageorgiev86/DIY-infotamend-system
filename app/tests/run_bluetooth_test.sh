#!/bin/sh
# End-to-end test of the Bluetooth phone code against fake BlueZ, oFono and obexd.
# Usage: run_bluetooth_test.sh BUILD_DIR OUTPUT_DIR
# Needs: dbus-daemon, Python 3 with python3-dbus and python3-gi.
set -eu

BUILD=$1
OUT=$2
HERE=$(cd "$(dirname "$0")" && pwd)
PY=${PYTHON:-/usr/bin/python3}
mkdir -p "$OUT"
LOG="$OUT/fake-bluetooth.log"
: > "$LOG"

SYS=$(dbus-daemon --config-file=/usr/share/dbus-1/session.conf --fork --print-address=1 --print-pid=1 | head -n 2)
SYS_ADDR=$(echo "$SYS" | sed -n 1p); SYS_PID=$(echo "$SYS" | sed -n 2p)
SES=$(dbus-daemon --config-file=/usr/share/dbus-1/session.conf --fork --print-address=1 --print-pid=1 | head -n 2)
SES_ADDR=$(echo "$SES" | sed -n 1p); SES_PID=$(echo "$SES" | sed -n 2p)

FAKE_TRIGGER_DIR="$OUT" "$PY" "$HERE/fake_bluetooth.py" "$SYS_ADDR" "$SES_ADDR" "$LOG" &
FAKE_PID=$!
cleanup() { kill "$FAKE_PID" "$SYS_PID" "$SES_PID" 2>/dev/null || true; }
trap cleanup EXIT
sleep 1

DBUS_SYSTEM_BUS_ADDRESS=$SYS_ADDR DBUS_SESSION_BUS_ADDRESS=$SES_ADDR \
RT3_OBEX_DELAY_MS=200 RT3_MAP_POLL_MS=1500 \
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software \
timeout 90 "$BUILD/rt3ui" --phone bluez --selftest "\
wait:3000,shot:$OUT/b1-home.png,\
Tel,shot:$OUT/b2-recent.png,List,shot:$OUT/b3-contacts.png,\
Ok,wait:1600,shot:$OUT/b4-call.png,Red,wait:400,\
Msgs,shot:$OUT/b5-messages.png,Digit2,wait:800,shot:$OUT/b6-sent.png,\
Audio,shot:$OUT/b7-music.png,Next,wait:400,shot:$OUT/b8-next.png,\
touch:$OUT/incoming,wait:800,shot:$OUT/b9-incoming.png,Green,wait:400,shot:$OUT/b10-answered.png,Red,wait:400,\
Msgs,touch:$OUT/sms,wait:2600,shot:$OUT/b11-new-sms.png,\
Tel,qthold:Key_Return,wait:300,shot:$OUT/b12-pairing.png" 2>&1 | grep -v "qt.qpa\|XDG\|saved" || true

echo "--- fake log"
cat "$LOG"
