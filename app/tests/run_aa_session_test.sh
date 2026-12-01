#!/bin/sh
# End-to-end test of the Android Auto session (needs rt3ui built with aasdk):
# a fake phone speaks the Android Auto protocol with TLS, streams H.264 video
# and audio; the test presses RT3 keys and checks what the phone receives.
# Usage: run_aa_session_test.sh BUILD_DIR OUTPUT_DIR
# Needs: openssl, gst-launch-1.0 with x264enc, Python 3.
set -eu

BUILD=$1
OUT=$2
HERE=$(cd "$(dirname "$0")" && pwd)
PY=${PYTHON:-/usr/bin/python3}
mkdir -p "$OUT"
LOG="$OUT/fake-aa-session.log"
: > "$LOG"
rm -f "$OUT/start" "$OUT/bye"

# the phone's TLS certificate (rt3ui does not check it) and its video
openssl req -x509 -newkey rsa:2048 -nodes -days 1 -subj "/CN=fake-phone" \
    -keyout "$OUT/phone.key" -out "$OUT/phone.crt" 2>/dev/null
gst-launch-1.0 -q videotestsrc num-buffers=90 pattern=smpte ! video/x-raw,width=800,height=480,framerate=30/1 ! \
    x264enc tune=zerolatency speed-preset=ultrafast key-int-max=30 aud=true ! \
    video/x-h264,stream-format=byte-stream,profile=constrained-baseline ! filesink location="$OUT/phone.h264"

"$PY" "$HERE/fake_aa_session.py" 127.0.0.1 15289 "$OUT/phone.crt" "$OUT/phone.key" "$OUT/phone.h264" "$OUT" "$LOG" &
FAKE_PID=$!
trap 'kill $FAKE_PID 2>/dev/null || true' EXIT

# no BlueZ here: the phone connects straight to the Wi-Fi port
QT_QPA_PLATFORM=${QPA:-offscreen} QT_QUICK_BACKEND=${QUICK_BACKEND-software} \
timeout 90 "$BUILD/rt3ui" --phone mock --no-dsp --android-auto --aa-password test1234 --aa-port 15289 --selftest "\
wait:600,Nav,touch:$OUT/start,wait:4000,check:aaState=projecting,shot:$OUT/aa-projecting.png,\
RotR,RotR,RotL,Down,Ok,hold:Ok,Esc,wait:500,\
sim:lights,wait:500,\
hold:VolPress,wait:800,check:aaState=paused,check:current=vehicle,shot:$OUT/aa-media-off.png,\
hold:VolPress,wait:300,check:aaState=waiting,\
touch:$OUT/bye,wait:2500,check:aaState=waiting,shot:$OUT/aa-ended.png"

echo "--- fake phone log"
cat "$LOG"
fail() { echo "android auto session test: FAILED: $1"; exit 1; }
grep -q "^tls TLS" "$LOG" || fail "no TLS"
grep -q "auth complete status 0" "$LOG" || fail "no auth complete"
grep -q "video resolution 1 height_margin 80 density 140" "$LOG" || fail "video config"
grep -q "audio media 48000 Hz 2 ch" "$LOG" || fail "media audio"
grep -q "input keys .*65536" "$LOG" || fail "rotary controller"
grep -q "video config status 2" "$LOG" || fail "video setup"
grep -q "video focus 1" "$LOG" || fail "video focus (1 = projected)"
grep -q "key binding status 0" "$LOG" || fail "key binding"
grep -q "driving status 0" "$LOG" || fail "driving status"
grep -q "night 0" "$LOG" || fail "night mode off"
grep -q "night 1" "$LOG" || fail "night mode on with the lights"
[ "$(grep -c '^rotary 1$' "$LOG")" -eq 2 ] || fail "two knob detents right"
grep -q "^rotary -1$" "$LOG" || fail "knob left"
grep -q "^key 20 down" "$LOG" || fail "down arrow"
grep -q "^key 23 down" "$LOG" || fail "OK"
grep -q "^key 84 down" "$LOG" || fail "hold OK = assistant"
grep -q "^key 4 down" "$LOG" || fail "ESC = back"
grep -Eq "acks video [1-9]" "$LOG" || fail "video acks"
grep -q "bye request from head unit, reason 1" "$LOG" || fail "media off (VOL held): no bye-bye to the phone"
grep -q "reader stopped" "$LOG" || fail "media off (VOL held) did not close the connection"
echo "android auto session test: ok"
