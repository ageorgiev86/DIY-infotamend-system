#!/bin/bash
# Switches the Pi's Wi-Fi between the Android Auto network and the home network.
# The Zero 2 W has one Wi-Fi chip: it is either the car's network or on your home network.
#
#   bash app/deploy/wifi.sh aa      the Android Auto network (as after a restart)
#   bash app/deploy/wifi.sh home    your home network, with internet (for updates)
#   bash app/deploy/wifi.sh         which one is on now
#
# "home" lasts until the next restart; then the Android Auto network comes back.
set -e
home_connection() {
    nmcli -t -f NAME,TYPE con show | awk -F: '$2 ~ /wireless/ && $1 != "aa-hotspot" {print $1; exit}'
}
case "${1:-}" in
    aa)
        sudo nmcli con up aa-hotspot
        echo "Android Auto network on. SSH: connect the computer to it and use  ssh $USER@10.0.0.1"
        ;;
    home)
        HOME_CON=$(home_connection)
        [ -n "$HOME_CON" ] || { echo "No home Wi-Fi connection saved (nmcli con show)."; exit 1; }
        echo "Switching to '$HOME_CON'. An SSH session over the Android Auto network ends here."
        sudo nmcli con down aa-hotspot 2>/dev/null || true
        sudo nmcli con up "$HOME_CON"
        ping -c 2 -W 3 github.com > /dev/null 2>&1 && echo "Internet: yes" || echo "Internet: no"
        ;;
    "")
        nmcli -t -f NAME,DEVICE con show --active | grep wlan0 || echo "Wi-Fi: not connected"
        ;;
    *)
        echo "Usage: bash app/deploy/wifi.sh [aa|home]"; exit 1 ;;
esac
