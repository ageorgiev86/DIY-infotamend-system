#!/usr/bin/python3
"""Fake RT3 keypad microcontroller on a pseudo terminal, for testing rt3ui's
UART link without hardware. Speaks firmware/keypad/keypad_protocol.h.

Writes the pseudo terminal's path to PORT_FILE, answers PING with HELLO, and
plays a step when the test creates TRIGGER_DIR/<step> (the file is removed):
  garbage  noise and a corrupted frame (must be ignored)
  tel      tap TEL
  menu2    tap MENU, then turn the centre knob 2 detents clockwise
  vol3     turn the VOL knob 3 detents up
  holdok   hold OK for 1 s (long press)
  holddown hold DOWN for 1.2 s (the app must repeat it)

Usage: fake_keypad.py PORT_FILE TRIGGER_DIR LOG_FILE
"""

import os
import pty
import sys
import time

port_file, trigger_dir, log_path = sys.argv[1:4]

SYNC, HELLO, KEY, ENCODER, PING = 0xA5, 0x01, 0x02, 0x03, 0x81
K_DOWN, K_OK, K_MENU, K_TEL = 2, 5, 8, 11
ENC_CENTER, ENC_VOLUME = 0, 1


def crc8(data):
    crc = 0
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = ((crc << 1) ^ 0x07) & 0xFF if crc & 0x80 else (crc << 1) & 0xFF
    return crc


def frame(kind, payload=b""):
    body = bytes([kind, len(payload)]) + bytes(payload)
    return bytes([SYNC]) + body + bytes([crc8(body)])


def log(text):
    with open(log_path, "a", encoding="utf-8") as f:
        f.write(text + "\n")


master, slave = pty.openpty()
os.set_blocking(master, False)
with open(port_file, "w") as f:
    f.write(os.ttyname(slave))


def send(data):
    os.write(master, data)


def tap(key):
    send(frame(KEY, [key, 1]))
    time.sleep(0.05)
    send(frame(KEY, [key, 0]))
    time.sleep(0.15)


def hold(key, seconds):
    send(frame(KEY, [key, 1]))
    time.sleep(seconds)
    send(frame(KEY, [key, 0]))


steps = {
    "garbage": lambda: send(b"\x00\x13\xa5\x02" + frame(KEY, [K_MENU, 1])[:-1] + b"\x00"),
    "tel": lambda: tap(K_TEL),
    "menu2": lambda: (tap(K_MENU), send(frame(ENCODER, [ENC_CENTER, 2]))),
    "vol3": lambda: send(frame(ENCODER, [ENC_VOLUME, 3])),
    "holdok": lambda: hold(K_OK, 1.0),
    "holddown": lambda: hold(K_DOWN, 1.2),
}

send(frame(HELLO, [1, 0]))
log("ready " + os.ttyname(slave))
buffer = b""
while True:
    try:
        buffer += os.read(master, 64)
    except (BlockingIOError, OSError):
        pass
    while len(buffer) >= 4 and PING in buffer:
        i = buffer.find(bytes([SYNC, PING]))
        if i < 0:
            buffer = buffer[-4:]
            break
        buffer = buffer[i + 4:]
        send(frame(HELLO, [1, 0]))
        log("ping")
    for name, action in steps.items():
        path = os.path.join(trigger_dir, name)
        if os.path.exists(path):
            os.remove(path)
            log("step " + name)
            action()
    time.sleep(0.02)
