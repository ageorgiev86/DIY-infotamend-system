#!/bin/bash
# Installs rt3ui on Raspberry Pi OS Bookworm (Zero 2 W for the tests, later CM4).
# Run as the normal user from inside the cloned repository:
#
#   bash app/deploy/install.sh                 everything except the two below
#   bash app/deploy/install.sh --aasdk         + Android Auto picture/sound (builds aasdk, ~1 h on a Zero 2 W)
#   bash app/deploy/install.sh --hotspot PASS  + the Wi-Fi network for wireless Android Auto
#                                                (from the next start the Pi is no longer on your home Wi-Fi)
#   bash app/deploy/install.sh --can 8000000   + CAN module (MCP2515, crystal in Hz) for recording the bus
#   bash app/deploy/install.sh --splash pic.jpg  + your start-up picture (logo on black), animated
#   bash app/deploy/install.sh --update        only: git pull, build, restart
#   bash app/deploy/install.sh --dry-run ...   print the commands without running them
#
# Safe to run again: every step checks what is already done.
set -euo pipefail

AASDK=0
HOTSPOT_PASS=""
CAN_OSC=""
SPLASH=""
UPDATE=0
DRY=0
SSID="C5-AndroidAuto"
while [ $# -gt 0 ]; do
    case "$1" in
        --aasdk) AASDK=1 ;;
        --hotspot) HOTSPOT_PASS="${2:-}"; shift ;;
        --ssid) SSID="${2:-}"; shift ;;
        --can) CAN_OSC="${2:-}"; shift ;;
        --splash) SPLASH="${2:-}"; shift ;;
        --update) UPDATE=1 ;;
        --dry-run) DRY=1 ;;
        -h|--help) sed -n '2,15p' "$0"; exit 0 ;;
        *) echo "unknown option: $1 (see --help)"; exit 1 ;;
    esac
    shift
done

REPO=$(cd "$(dirname "$0")/../.." && pwd)
BUILD="$REPO/build"
CFG="$HOME/.config"
STEP=0

say() { STEP=$((STEP + 1)); printf '\n\033[1;34m[%d] %s\033[0m\n' "$STEP" "$*"; }
note() { printf '    %s\n' "$*"; }
run() { if [ $DRY = 1 ]; then printf '    $ %s\n' "$*"; else "$@"; fi; }
# write a file (with sudo if it is outside $HOME) only when its content changes
put() {
    local path=$1 content=$2
    if [ -f "$path" ] && [ "$(cat "$path")" = "$content" ]; then note "unchanged: $path"; return; fi
    if [ $DRY = 1 ]; then note "would write $path"; return; fi
    if [[ "$path" == "$HOME"/* ]]; then mkdir -p "$(dirname "$path")"; printf '%s\n' "$content" > "$path"
    else sudo mkdir -p "$(dirname "$path")"; printf '%s\n' "$content" | sudo tee "$path" > /dev/null; fi
    note "written: $path"
}

# ---------------------------------------------------------------- checks

if [ -n "$SPLASH" ]; then
    [ -f "$SPLASH" ] || { echo "--splash: no file '$SPLASH'"; exit 1; }
    SPLASH=$(cd "$(dirname "$SPLASH")" && pwd)/$(basename "$SPLASH")
fi

if [ "$(id -u)" = 0 ]; then echo "Run as your normal user, not with sudo (the script calls sudo itself)."; exit 1; fi
# Ask for the sudo password once, then keep it valid until the script ends
# (building aasdk takes about an hour, sudo forgets the password after 15 minutes).
# In the background (nohup ... &) run "sudo -v" first: a background job cannot ask.
if [ $DRY = 0 ]; then
    if ! sudo -n true 2>/dev/null; then
        if [ -t 0 ]; then sudo -v || exit 1
        else echo "Needs the sudo password: run  sudo -v  first, then start this again."; exit 1; fi
    fi
    ( while kill -0 $$ 2>/dev/null; do sudo -n true 2>/dev/null; sleep 50; done ) &
fi
if [ ! -f "$REPO/app/CMakeLists.txt" ]; then echo "Run it from the cloned repository (app/CMakeLists.txt not found)."; exit 1; fi
. /etc/os-release
if [ "${VERSION_CODENAME:-}" != "bookworm" ]; then
    echo "Warning: made for Raspberry Pi OS Bookworm, this is '${PRETTY_NAME:-unknown}'."
fi
MODEL="not a Raspberry Pi"
[ -r /proc/device-tree/model ] && MODEL=$(tr -d '\0' < /proc/device-tree/model)
MEM_MB=$(awk '/MemTotal/ {print int($2/1024)}' /proc/meminfo)
# 512 MB (Zero 2 W): one compiler at a time, two of them run out of memory even with swap
JOBS=$([ "$MEM_MB" -lt 1500 ] && echo 1 || echo 4)
echo "rt3ui install: $MODEL, ${MEM_MB} MB, repository $REPO"

# Building needs about 1 GB of swap on 512 MB. Raspberry Pi OS uses dphys-swapfile
# (Bookworm) or a small zram (newer): with neither big enough, add a swap file.
ensure_swap() {
    [ "$MEM_MB" -lt 1500 ] || return 0
    local swap_mb
    swap_mb=$(awk '/SwapTotal/ {print int($2/1024)}' /proc/meminfo)
    say "Swap for building (${MEM_MB} MB memory, ${swap_mb} MB swap now)"
    if [ "$swap_mb" -ge 900 ]; then note "enough"; return 0; fi
    if [ -f /etc/dphys-swapfile ]; then
        run sudo sed -i 's/^#\?CONF_SWAPSIZE=.*/CONF_SWAPSIZE=1024/' /etc/dphys-swapfile
        run sudo systemctl restart dphys-swapfile
    else
        if [ ! -f /swapfile-rt3 ]; then
            run sudo fallocate -l 1G /swapfile-rt3 || run sudo dd if=/dev/zero of=/swapfile-rt3 bs=1M count=1024
            run sudo chmod 600 /swapfile-rt3
            run sudo mkswap /swapfile-rt3
        fi
        run sudo swapon /swapfile-rt3 2>/dev/null || true
        grep -q swapfile-rt3 /etc/fstab || run sudo sh -c 'echo "/swapfile-rt3 none swap sw 0 0" >> /etc/fstab'
    fi
}

build_app() {
    ensure_swap
    say "Build the app"
    run cmake -S "$REPO/app" -B "$BUILD" -DCMAKE_BUILD_TYPE=Release
    run cmake --build "$BUILD" -j"$JOBS"
}

if [ $UPDATE = 1 ]; then
    say "Update"
    run git -C "$REPO" pull --ff-only
    build_app
    run systemctl --user restart rt3ui
    echo; echo "Updated and restarted."
    exit 0
fi

# ---------------------------------------------------------------- 1. packages

say "Packages (apt)"
PKGS=(git cmake g++ pkg-config
      qt6-base-dev qt6-declarative-dev qt6-multimedia-dev qt6-websockets-dev qt6-serialport-dev
      qml6-module-qtquick qml6-module-qtquick-window qml6-module-qtqml-workerscript qml6-module-qtmultimedia
      gstreamer1.0-plugins-good gstreamer1.0-plugins-bad gstreamer1.0-libav
      libgstreamer1.0-dev libgstreamer-plugins-base1.0-dev
      fonts-inter espeak-ng
      bluez bluez-obexd ofono pipewire pipewire-audio wireplumber libspa-0.2-bluetooth
      i2c-tools alsa-utils curl python3)
MISSING=()
for p in "${PKGS[@]}"; do dpkg -s "$p" > /dev/null 2>&1 || MISSING+=("$p"); done
if [ ${#MISSING[@]} -gt 0 ]; then
    run sudo apt-get update
    run sudo apt-get install -y "${MISSING[@]}"
else
    note "all installed"
fi

# ---------------------------------------------------------------- 2. swap for building on 512 MB

ensure_swap

# ---------------------------------------------------------------- 3. hardware interfaces and rights

say "UART (keypad), I2C (radio), user groups"
if command -v raspi-config > /dev/null; then
    run sudo raspi-config nonint do_i2c 0           # 0 = on
    run sudo raspi-config nonint do_serial_cons 1   # no login console on the serial port
    run sudo raspi-config nonint do_serial_hw 0     # serial port hardware on
else
    note "no raspi-config: turn on I2C and the serial port by hand"
fi
for g in video render input gpio i2c dialout bluetooth audio; do
    if getent group "$g" > /dev/null && ! id -nG "$USER" | tr ' ' '\n' | grep -qx "$g"; then
        run sudo usermod -aG "$g" "$USER"
    fi
done

# ---------------------------------------------------------------- 4. Bluetooth calls through oFono

say "Bluetooth: calls through oFono, rights"
put /etc/wireplumber/bluetooth.lua.d/60-rt3ui.lua 'bluez_monitor.properties["bluez5.hfphsp-backend"] = "ofono"'
# WirePlumber 0.5 (Raspberry Pi OS Trixie) no longer reads the .lua file above
put /etc/wireplumber/wireplumber.conf.d/60-rt3ui.conf 'monitor.bluez.properties = {
  bluez5.hfphsp-backend = "ofono"
}'
put /etc/dbus-1/system.d/rt3ui-ofono.conf "$(sed "s/USERNAME/$USER/" "$REPO/app/deploy/rt3ui-ofono.conf")"
run sudo systemctl reload dbus || true
run sudo systemctl enable --now ofono
# show up on phones as car audio (with no device class some phones hide it from the list)
if [ -f /etc/bluetooth/main.conf ] && ! grep -q '^Class *= *0x200420' /etc/bluetooth/main.conf; then
    run sudo sed -i 's/^#\? *Class *=.*/Class = 0x200420/' /etc/bluetooth/main.conf
    grep -q '^Class *=' /etc/bluetooth/main.conf || run sudo sed -i '/^\[General\]/a Class = 0x200420' /etc/bluetooth/main.conf
    run sudo systemctl restart bluetooth
fi

# ---------------------------------------------------------------- 4b. shutting down when the ignition stays off

say "Right to shut the system down (ignition off)"
put /etc/polkit-1/rules.d/50-rt3ui-poweroff.rules "// rt3ui may shut the system down when the car's ignition stays off
polkit.addRule(function (action, subject) {
    if ((action.id == \"org.freedesktop.login1.power-off\" ||
         action.id == \"org.freedesktop.login1.power-off-multiple-sessions\") && subject.user == \"$USER\")
        return polkit.Result.YES;
});"

# ---------------------------------------------------------------- 5. sound processing

say "Sound: virtual sound card for CamillaDSP"
put /etc/modules-load.d/snd-aloop.conf 'snd-aloop'
run sudo modprobe snd-aloop || note "snd-aloop not loaded now; it will be after a restart"

say "CamillaDSP"
if [ -x "$HOME/camilladsp/camilladsp" ]; then
    note "already in ~/camilladsp ($("$HOME/camilladsp/camilladsp" --version 2>/dev/null || echo '?'))"
else
    URL=$(curl -fsSL https://api.github.com/repos/HEnquist/camilladsp/releases/latest 2>/dev/null \
          | grep -o '"browser_download_url": *"[^"]*linux-aarch64[^"]*\.tar\.gz"' | head -1 | cut -d'"' -f4 || true)
    # the version tested with (if GitHub's API does not answer)
    [ -n "$URL" ] || URL="https://github.com/HEnquist/camilladsp/releases/download/v4.1.3/camilladsp-linux-aarch64.tar.gz"
    if [ -n "$URL" ]; then
        note "downloading $URL"
        run mkdir -p "$HOME/camilladsp"
        if [ $DRY = 0 ]; then curl -fsSL "$URL" | tar -xz -C "$HOME/camilladsp"; fi
    else
        note "could not find the download; get the linux-aarch64 build from github.com/HEnquist/camilladsp/releases into ~/camilladsp/"
    fi
fi
[ -f "$CFG/camilladsp/camilladsp.yml" ] || put "$CFG/camilladsp/camilladsp.yml" "$(cat "$REPO/app/deploy/camilladsp.yml")"

# ---------------------------------------------------------------- 6. Android Auto picture and sound (optional, long)

if [ $AASDK = 1 ]; then
    say "aasdk for Android Auto (this takes a while)"
    if [ -f /usr/local/lib/cmake/aasdk/aasdkConfig.cmake ]; then note "already installed"
    else
        run sudo apt-get install -y libboost-system-dev libboost-log-dev libusb-1.0-0-dev libssl-dev \
            libprotobuf-dev protobuf-compiler libabsl-dev
        SRC="$HOME/src/aasdk"
        # the version the app was built and tested with
        AASDK_REV=9bf6adf933665dee26532201719fac14a047ccf1
        if [ ! -d "$SRC/.git" ]; then
            run mkdir -p "$SRC"
            run git -C "$SRC" init -q
            run git -C "$SRC" remote add origin https://github.com/opencardev/aasdk.git
        fi
        run git -C "$SRC" fetch --depth 1 origin "$AASDK_REV"
        run git -C "$SRC" checkout -q FETCH_HEAD
        run cmake -S "$SRC" -B "$SRC/build" -DCMAKE_BUILD_TYPE=Release -DSKIP_BUILD_PROTOBUF=ON -DSKIP_BUILD_ABSL=ON
        run cmake --build "$SRC/build" -j"$([ "$MEM_MB" -lt 1500 ] && echo 1 || echo 3)"
        run sudo cmake --install "$SRC/build"
        run sudo ldconfig
    fi
fi

# ---------------------------------------------------------------- 6b. CAN module (optional)

if [ -n "$CAN_OSC" ]; then
    say "CAN module MCP2515 (crystal $CAN_OSC Hz, interrupt GPIO 25)"
    case "$CAN_OSC" in 8000000|12000000|16000000|20000000) ;; *) echo "--can wants the crystal in Hz: 8000000, 12000000 or 16000000"; exit 1 ;; esac
    BOOTCFG=/boot/firmware/config.txt
    [ -f "$BOOTCFG" ] || BOOTCFG=/boot/config.txt
    if grep -q '^dtoverlay=mcp2515-can0' "$BOOTCFG" 2>/dev/null; then note "already in $BOOTCFG"
    else
        run sudo sh -c "printf '\n# CAN module for rt3ui\ndtparam=spi=on\ndtoverlay=mcp2515-can0,oscillator=$CAN_OSC,interrupt=25\n' >> $BOOTCFG"
    fi
    dpkg -s can-utils > /dev/null 2>&1 || run sudo apt-get install -y can-utils
    note "after the restart: python3 app/tools/can_record.py --detect  (docs/can-sniffing.md)"
fi

# ---------------------------------------------------------------- 6c. logo while starting (optional)

if [ -n "$SPLASH" ]; then
    say "Start-up picture, animated"
    for p in plymouth python3-numpy python3-pil; do
        dpkg -s "$p" > /dev/null 2>&1 || run sudo apt-get install -y "$p"
    done
    note "cutting the picture into layers (up to a minute)"
    SPLASH_DIR="$CFG/rt3ui/splash"
    run rm -rf "$SPLASH_DIR"
    run python3 -I "$REPO/app/tools/splash_prep.py" "$SPLASH" "$SPLASH_DIR"
    THEME=/usr/share/plymouth/themes/rt3
    run sudo rm -rf "$THEME"
    run sudo mkdir -p "$THEME"
    run sudo cp "$REPO/app/deploy/splash/rt3.plymouth" "$THEME/"
    if [ $DRY = 0 ]; then sudo cp "$SPLASH_DIR"/* "$THEME/"; else note "would copy $SPLASH_DIR/* to $THEME/"; fi
    note "making the boot image with the picture (a minute or two)"
    if command -v plymouth-set-default-theme > /dev/null; then
        run sudo plymouth-set-default-theme -R rt3
    else
        put /etc/plymouth/plymouthd.conf "[Daemon]
Theme=rt3"
        run sudo update-initramfs -u
    fi
    BOOTCFG=/boot/firmware/config.txt
    [ -f "$BOOTCFG" ] || BOOTCFG=/boot/config.txt
    # no rainbow square at power-on
    grep -q '^disable_splash=1' "$BOOTCFG" 2>/dev/null \
        || run sudo sh -c "printf '\n# rt3ui: no rainbow square at power-on\ndisable_splash=1\n' >> $BOOTCFG"
    # kernel: show the logo, no text, no Raspberry Pi logos, no cursor
    CMDLINE=/boot/firmware/cmdline.txt
    [ -f "$CMDLINE" ] || CMDLINE=/boot/cmdline.txt
    if [ -f "$CMDLINE" ]; then
        LINE=$(head -1 "$CMDLINE")
        NEW=$LINE
        for w in quiet splash plymouth.ignore-serial-consoles logo.nologo vt.global_cursor_default=0 loglevel=3; do
            [[ " $NEW " == *" $w "* ]] || NEW="$NEW $w"
        done
        if [ "$NEW" != "$LINE" ]; then
            run sudo cp "$CMDLINE" "$CMDLINE.before-rt3ui"
            put "$CMDLINE" "$NEW"
        else
            note "unchanged: $CMDLINE"
        fi
    else
        note "no cmdline.txt found: add 'quiet splash logo.nologo' to the kernel command line by hand"
    fi
    # keep the logo on the screen until the app draws, instead of a moment of black
    put /etc/systemd/system/plymouth-quit.service.d/rt3ui.conf "[Service]
ExecStart=
ExecStart=-/usr/bin/plymouth quit --retain-splash"
    run sudo systemctl daemon-reload
fi

# ---------------------------------------------------------------- 7. build

build_app

# ---------------------------------------------------------------- 8. settings and autostart

say "Settings (~/.config/rt3ui.env) and autostart"
ENV="$CFG/rt3ui.env"
if [ ! -f "$ENV" ]; then
    put "$ENV" "# Options for rt3ui; after a change: systemctl --user restart rt3ui
# Bench test: two buttons to GND on GPIO 17 (reverse) and 27 (lights).
RT3UI_OPTIONS=--gpio-reverse 17 --gpio-lights 27
# 7\" Full HD panel: uncomment. 1024x600: 1.25, 1280x720: 1.5, 1920x1200: 2.4
#QT_SCALE_FACTOR=2.25
# Ignition (ACC) wire through an optocoupler on GPIO 22: dark and silent when off,
# shutdown after a minute, as the car's electronics. On the bench use a switch, not a push button
# (open = ignition off). Add when wired:  --gpio-ignition 22 --poweroff
# Add when connected:  --keypad /dev/serial0
#   --radio tef6686 --radio-patch $CFG/rt3ui/tef-patch.bin --radio-lut $CFG/rt3ui/tef-lut.bin
#   --android-auto --aa-ssid $SSID --aa-password PASSWORD
#   --camera-mirror"
else
    note "kept your $ENV"
fi
if [ -n "$SPLASH" ] && [ $DRY = 0 ]; then
    if grep -q -- '--splash' "$ENV"; then
        sed -i "s|--splash [^ ]*|--splash $CFG/rt3ui/splash|" "$ENV"
    else
        sed -i "s|^RT3UI_OPTIONS=\(.*\)|RT3UI_OPTIONS=\1 --splash $CFG/rt3ui/splash|" "$ENV"
        note "added --splash to $ENV"
    fi
fi
SERVICE=$(sed "s#%h/diy-infotamend-system#$REPO#g" "$REPO/app/deploy/rt3ui.service")
put "$CFG/systemd/user/rt3ui.service" "$SERVICE"
put "$CFG/systemd/user/camilladsp.service" "$(cat "$REPO/app/deploy/camilladsp.service")"
run systemctl --user daemon-reload
run systemctl --user enable rt3ui
[ -x "$HOME/camilladsp/camilladsp" ] && run systemctl --user enable camilladsp
run sudo loginctl enable-linger "$USER"

# ---------------------------------------------------------------- 9. Wi-Fi network for Android Auto (optional)

if [ -n "$HOTSPOT_PASS" ]; then
    say "Wi-Fi network '$SSID' for wireless Android Auto"
    if [ ${#HOTSPOT_PASS} -lt 8 ]; then echo "The Wi-Fi password needs at least 8 characters."; exit 1; fi
    BAND="bg"; CHANNEL=""
    if [[ "$MODEL" == *"Compute Module 4"* ]]; then BAND=a; CHANNEL="802-11-wireless.channel 36"; fi
    dpkg -s dnsmasq-base > /dev/null 2>&1 || run sudo apt-get install -y dnsmasq-base
    if nmcli -t -f NAME con show 2>/dev/null | grep -qx aa-hotspot; then note "already set up (aa-hotspot)"
    else
        # shellcheck disable=SC2086
        run sudo nmcli con add type wifi ifname wlan0 con-name aa-hotspot autoconnect yes \
            ssid "$SSID" mode ap 802-11-wireless.band $BAND $CHANNEL \
            ipv4.method shared ipv4.addresses 10.0.0.1/24 \
            wifi-sec.key-mgmt wpa-psk wifi-sec.psk "$HOTSPOT_PASS" \
            connection.autoconnect-priority 100
    fi
    if [ $DRY = 0 ] && ! grep -q -- '--android-auto' "$ENV"; then
        sed -i "s|^RT3UI_OPTIONS=\(.*\)|RT3UI_OPTIONS=\1 --android-auto --aa-ssid $SSID --aa-password $HOTSPOT_PASS|" "$ENV"
        note "added --android-auto to $ENV"
    fi
    note "From the next start the Pi makes the '$SSID' network instead of joining your home Wi-Fi."
    note "SSH then: connect the computer to '$SSID' and use  ssh $USER@10.0.0.1"
    note "Back to the home Wi-Fi for a while (updates):  bash app/deploy/wifi.sh home"
fi

# ---------------------------------------------------------------- done

echo
echo "Done. Restart the Pi:  sudo reboot"
echo "After the restart the app starts by itself on the screen."
echo "  logs:     journalctl --user -u rt3ui -f"
echo "  options:  $ENV  (then: systemctl --user restart rt3ui)"
echo "  update:   bash app/deploy/install.sh --update"
echo "  problem:  bash app/deploy/report.sh  and send me the file it makes"
echo "Tests to do, in order: docs/test-plan.md"
