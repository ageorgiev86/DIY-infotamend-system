#!/bin/sh
# End-to-end test of the wireless Android Auto start-up against a fake BlueZ
# and a fake phone: Bluetooth exchange, Wi-Fi details, TCP connection.
# Usage: run_aa_test.sh BUILD_DIR OUTPUT_DIR
# Needs: dbus-daemon, Python 3 with python3-dbus and python3-gi.
set -eu

BUILD=$1
OUT=$2
HERE=$(cd "$(dirname "$0")" && pwd)
PY=${PYTHON:-/usr/bin/python3}
mkdir -p "$OUT"
LOG="$OUT/fake-aa.log"
: > "$LOG"
rm -f "$OUT/connect" "$OUT/leave" "$OUT/badpass"

SYS=$(dbus-daemon --config-file=/usr/share/dbus-1/session.conf --fork --print-address=1 --print-pid=1 | head -n 2)
SYS_ADDR=$(echo "$SYS" | sed -n 1p); SYS_PID=$(echo "$SYS" | sed -n 2p)

"$PY" "$HERE/fake_aa_phone.py" "$SYS_ADDR" "$OUT" "$LOG" &
FAKE_PID=$!
cleanup() { kill "$FAKE_PID" "$SYS_PID" 2>/dev/null || true; }
trap cleanup EXIT
sleep 1

DBUS_SYSTEM_BUS_ADDRESS=$SYS_ADDR QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software \
timeout 60 "$BUILD/rt3ui" --phone mock --no-dsp --android-auto \
    --aa-ssid TestNet --aa-password secret123 --aa-ip 127.0.0.1 --aa-port 15288 --aa-wifi lo --selftest "\
wait:800,Nav,check:aaState=waiting,shot:$OUT/aa1-waiting.png,\
touch:$OUT/connect,wait:1500,check:aaState=connected,check:aaPhone=Pixel 8,shot:$OUT/aa2-connected.png,\
touch:$OUT/leave,wait:800,check:aaState=waiting,\
touch:$OUT/badpass,wait:1200,check:aaState=error,shot:$OUT/aa3-error.png"

echo "--- fake log"
cat "$LOG"
grep -q "ssid TestNet password secret123 bssid 00:00:00:00:00:00 security 5 type 1" "$LOG"
grep -q "phone connected over tcp to 127.0.0.1 15288" "$LOG"
echo "android auto test: ok"
