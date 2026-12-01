#!/bin/bash
# Collects what is needed to find a problem on the Pi into one text file.
# Run:  bash app/deploy/report.sh      -> ~/rt3ui-report-DATE.txt
# It holds no passwords: the Android Auto Wi-Fi password is masked.
OUT="$HOME/rt3ui-report-$(date +%Y%m%d-%H%M).txt"
REPO=$(cd "$(dirname "$0")/../.." && pwd)

section() { printf '\n===== %s =====\n' "$1"; }
cmd() { printf '\n$ %s\n' "$*"; "$@" 2>&1 | head -n 200; }

{
    section "system"
    tr -d '\0' < /proc/device-tree/model 2>/dev/null; echo
    cmd uname -a
    grep PRETTY_NAME /etc/os-release
    cmd free -m
    cmd vcgencmd measure_temp
    cmd vcgencmd get_throttled
    cmd uptime
    cmd systemd-analyze

    section "app"
    cmd git -C "$REPO" log -1 --oneline
    cmd ls -la "$REPO/build/rt3ui"
    printf '\n$ cat ~/.config/rt3ui.env (passwords masked)\n'
    sed -E 's/(--aa-password )[^ ]+/\1***/' "$HOME/.config/rt3ui.env" 2>&1
    cmd systemctl --user status rt3ui --no-pager
    cmd journalctl --user -u rt3ui -b --no-pager -n 300

    section "sound"
    cmd aplay -L
    cmd wpctl status
    cmd systemctl --user status camilladsp --no-pager
    cmd journalctl --user -u camilladsp -b --no-pager -n 60

    section "bluetooth"
    cmd bluetoothctl show
    cmd bluetoothctl devices
    cmd systemctl status ofono --no-pager
    cmd journalctl -u ofono -b --no-pager -n 60

    section "hardware"
    cmd ls -la /dev/serial0 /dev/i2c-1 /dev/video0 /dev/gpiochip0
    cmd i2cdetect -y 1
    cmd v4l2-ctl --list-devices
    cmd groups

    section "network (Android Auto)"
    cmd nmcli -t -f NAME,TYPE,DEVICE con show --active
    cmd ip -4 addr show wlan0
} > "$OUT"
echo "Written: $OUT"
echo "Send me this file (or paste it)."
