#!/usr/bin/python3
"""Fake BlueZ and a fake phone for testing wireless Android Auto start-up.

Owns org.bluez on the given (private) system bus with ProfileManager1 and one
paired phone. When the test creates TRIGGER_DIR/<step> (the file is removed):
  connect   the phone opens the Android Auto service: BlueZ hands rt3ui one end
            of a socket pair, the phone plays its part on the other end, then
            connects over TCP to the address rt3ui gave it
  leave     the phone closes the TCP connection
  badpass   like connect, but the phone reports a wrong Wi-Fi password
Usage: fake_aa_phone.py BUS_ADDRESS TRIGGER_DIR LOG_FILE
"""

import os
import socket
import sys
import threading

import dbus
import dbus.mainloop.glib
import dbus.service
from gi.repository import GLib

bus_address, trigger_dir, log_path = sys.argv[1:4]
DEV = "/org/bluez/hci0/dev_11_22_33_44_55_66"
AA_UUID = "4de17a00-52cb-11e6-bdf4-0002a5d5c51b"


def log(*parts):
    with open(log_path, "a", encoding="utf-8") as f:
        f.write(" ".join(str(p) for p in parts) + "\n")


# ---------------------------------------------------------------- protobuf, by hand

def varint(v):
    v &= (1 << 64) - 1
    out = b""
    while v >= 0x80:
        out += bytes([(v & 0x7F) | 0x80])
        v >>= 7
    return out + bytes([v])


def field_int(n, v):
    return varint(n << 3) + varint(v)


def decode(data):
    fields, pos = {}, 0
    while pos < len(data):
        key, shift = 0, 0
        while True:
            b = data[pos]; pos += 1
            key |= (b & 0x7F) << shift; shift += 7
            if not b & 0x80:
                break
        n, t = key >> 3, key & 7
        if t == 0:
            v, shift = 0, 0
            while True:
                b = data[pos]; pos += 1
                v |= (b & 0x7F) << shift; shift += 7
                if not b & 0x80:
                    break
            fields[n] = v
        else:
            ln, shift = 0, 0
            while True:
                b = data[pos]; pos += 1
                ln |= (b & 0x7F) << shift; shift += 7
                if not b & 0x80:
                    break
            fields[n] = data[pos:pos + ln].decode(); pos += ln
    return fields


def frame(msg_id, payload=b""):
    return len(payload).to_bytes(2, "big") + msg_id.to_bytes(2, "big") + payload


def read_frame(sock):
    head = b""
    while len(head) < 4:
        head += sock.recv(4 - len(head))
    ln, msg_id = int.from_bytes(head[:2], "big"), int.from_bytes(head[2:], "big")
    payload = b""
    while len(payload) < ln:
        payload += sock.recv(ln - len(payload))
    return msg_id, decode(payload)


# ---------------------------------------------------------------- the phone

state = {"profile": None, "owner": None, "tcp": None}


def phone(sock, bad_password):
    msg_id, f = read_frame(sock)
    log("phone got", msg_id, "ip", f.get(1), "port", f.get(2))
    ip, port = f[1], f[2]
    sock.sendall(frame(2))                                  # WifiInfoRequest
    msg_id, f = read_frame(sock)
    log("phone got", msg_id, "ssid", f.get(1), "password", f.get(2), "bssid", f.get(3), "security", f.get(4), "type", f.get(5))
    if bad_password:
        sock.sendall(frame(7, field_int(3, -3)))           # WifiStartResponse: wrong password
        log("phone reported wrong password")
        return
    sock.sendall(frame(7, field_int(3, 0)))                # WifiStartResponse: ok
    sock.sendall(frame(6, field_int(1, 0)))                # WifiConnectionStatus: ok
    tcp = socket.create_connection((ip, port), timeout=5)
    state["tcp"] = tcp
    log("phone connected over tcp to", ip, port)


def connect(bad_password=False):
    if not state["profile"]:
        log("no profile registered")
        return
    ours, theirs = socket.socketpair()
    obj = conn.get_object(state["owner"], state["profile"])
    profile = dbus.Interface(obj, "org.bluez.Profile1")
    threading.Thread(target=phone, args=(theirs, bad_password), daemon=True).start()
    # BlueZ does not wait for the answer: rt3ui may ask about the device meanwhile
    profile.NewConnection(dbus.ObjectPath(DEV), dbus.types.UnixFd(ours.fileno()), {},
                          reply_handler=lambda: log("NewConnection answered"),
                          error_handler=lambda e: log("NewConnection failed", e))
    ours.close()


class ProfileManager(dbus.service.Object):
    @dbus.service.method("org.bluez.ProfileManager1", in_signature="osa{sv}", sender_keyword="sender")
    def RegisterProfile(self, path, uuid, options, sender=None):
        log("RegisterProfile", path, uuid, "channel", int(options.get("Channel", 0)), "role", options.get("Role"))
        if uuid == AA_UUID:
            state["profile"], state["owner"] = path, sender


class Device(dbus.service.Object):
    @dbus.service.method("org.freedesktop.DBus.Properties", in_signature="ss", out_signature="v")
    def Get(self, iface, name):
        return {"Alias": "Pixel 8", "Name": "Pixel 8"}.get(name, "")


def poll():
    for name in ("connect", "badpass", "leave"):
        path = os.path.join(trigger_dir, name)
        if os.path.exists(path):
            os.remove(path)
            log("step", name)
            if name == "leave":
                if state["tcp"]:
                    state["tcp"].close()
                    state["tcp"] = None
            else:
                connect(name == "badpass")
    return True


dbus.mainloop.glib.DBusGMainLoop(set_as_default=True)
conn = dbus.bus.BusConnection(bus_address)
name = dbus.service.BusName("org.bluez", conn)
ProfileManager(conn, "/org/bluez")
Device(conn, DEV)
GLib.timeout_add(50, poll)
log("ready")
GLib.MainLoop().run()
