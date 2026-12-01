#!/usr/bin/python3
"""Fake phone for an Android Auto session, to test rt3ui's projection without a phone.

Speaks the phone's side of the Android Auto protocol over TCP: version
exchange, TLS (the phone is the TLS server; rt3ui does not check its
certificate), service discovery, opening the channels, H.264 video, media
audio, key binding and sensors. Logs what rt3ui sends: service discovery,
key presses and knob turns, night mode.

Frames: [channel][flags][size:2] (+[total:4] on the first of several), flags =
frame type (1 first, 2 last, 3 whole) | 4 control | 8 encrypted; the message
inside is [id:2][protobuf].

When the test creates TRIGGER_DIR/<step> (removed):
  start   connect to rt3ui and run the session
  bye     the phone ends Android Auto
Usage: fake_aa_session.py HOST PORT CERT KEY VIDEO_FILE TRIGGER_DIR LOG_FILE
"""

import os
import socket
import ssl
import struct
import sys
import threading
import time

host, port, cert, key, video_file, trigger_dir, log_path = sys.argv[1:8]
port = int(port)
lock = threading.Lock()


def log(*parts):
    with lock, open(log_path, "a", encoding="utf-8") as f:
        f.write(" ".join(str(p) for p in parts) + "\n")


# ---------------------------------------------------------------- protobuf, by hand

def varint(v):
    v &= (1 << 64) - 1
    out = b""
    while v >= 0x80:
        out += bytes([(v & 0x7F) | 0x80])
        v >>= 7
    return out + bytes([v])


def fint(n, v):
    return varint(n << 3) + varint(v)


def fbytes(n, b):
    if isinstance(b, str):
        b = b.encode()
    return varint((n << 3) | 2) + varint(len(b)) + b


def decode(data):
    """field -> list of values (int, or bytes for length-delimited)"""
    out, pos = {}, 0

    def rv():
        nonlocal pos
        v, shift = 0, 0
        while True:
            b = data[pos]; pos += 1
            v |= (b & 0x7F) << shift; shift += 7
            if not b & 0x80:
                return v
    while pos < len(data):
        k = rv()
        n, t = k >> 3, k & 7
        if t == 0:
            out.setdefault(n, []).append(rv())
        elif t == 2:
            ln = rv()
            out.setdefault(n, []).append(data[pos:pos + ln]); pos += ln
        elif t == 5:
            pos += 4
        elif t == 1:
            pos += 8
    return out


def packed(b):
    vals, pos = [], 0
    while pos < len(b):
        v, shift = 0, 0
        while True:
            x = b[pos]; pos += 1
            v |= (x & 0x7F) << shift; shift += 7
            if not x & 0x80:
                break
        vals.append(v)
    return vals


# ---------------------------------------------------------------- the connection

class Phone:
    def __init__(self):
        self.sock = socket.create_connection((host, port), timeout=10)
        self.sock.settimeout(None)
        ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        ctx.load_cert_chain(cert, key)
        ctx.maximum_version = ssl.TLSVersion.TLSv1_2     # what phones use for Android Auto (and aasdk expects)
        self.inc, self.out = ssl.MemoryBIO(), ssl.MemoryBIO()
        self.tls = ctx.wrap_bio(self.inc, self.out, server_side=True)
        self.secure = False
        self.send_lock = threading.Lock()
        self.partial = {}

    def recv_exact(self, n):
        buf = b""
        while len(buf) < n:
            chunk = self.sock.recv(n - len(buf))
            if not chunk:
                raise EOFError("rt3ui closed the connection")
            buf += chunk
        return buf

    def encrypt(self, data):
        self.tls.write(data)
        return self.out.read()

    def decrypt(self, data):
        self.inc.write(data)
        out = b""
        while True:
            try:
                out += self.tls.read(65536)
            except ssl.SSLWantReadError:
                return out

    def send(self, channel, msg_id, payload=b"", control=False, encrypted=True):
        message = struct.pack(">H", msg_id) + payload
        with self.send_lock:
            chunks = [message[i:i + 16000] for i in range(0, len(message), 16000)] or [b""]
            for i, chunk in enumerate(chunks):
                kind = 3 if len(chunks) == 1 else (1 if i == 0 else 2 if i == len(chunks) - 1 else 0)
                body = self.encrypt(chunk) if encrypted else chunk
                flags = kind | (4 if control else 0) | (8 if encrypted else 0)
                head = bytes([channel, flags]) + struct.pack(">H", len(body))
                if kind == 1:
                    head += struct.pack(">I", len(message))
                self.sock.sendall(head + body)

    def receive(self):
        """one whole message: (channel, control, id, payload)"""
        while True:
            channel, flags = self.recv_exact(2)
            kind = flags & 3
            size = struct.unpack(">H", self.recv_exact(2))[0]
            if kind == 1:
                self.recv_exact(4)
            body = self.recv_exact(size)
            if flags & 8:
                body = self.decrypt(body)
            buf = self.partial.get(channel, b"") + body
            if kind in (1, 0):
                self.partial[channel] = buf
                continue
            self.partial.pop(channel, None)
            return channel, bool(flags & 4), struct.unpack(">H", buf[:2])[0], buf[2:]


# ---------------------------------------------------------------- the session

def session(stop_event):
    p = Phone()
    log("connected")
    ch, _, mid, payload = p.receive()
    major, minor = struct.unpack(">HH", payload[:4])
    log("version request", major, minor)
    p.send(0, 2, struct.pack(">HHh", 1, 7, 0), control=True, encrypted=False)

    # TLS: rt3ui is the client, its records come in ENCAPSULATED_SSL messages
    while True:
        ch, _, mid, payload = p.receive()
        if mid == 3:
            p.inc.write(payload)
            try:
                p.tls.do_handshake()
            except ssl.SSLWantReadError:
                pass
            out = p.out.read()
            if out:
                p.send(0, 3, out, control=True, encrypted=False)
        elif mid == 4:
            log("auth complete status", decode(payload).get(1, [0])[0])
            break
    log("tls", p.tls.version())

    p.send(0, 5, fbytes(4, "Pixel 8") + fbytes(5, "Fake phone"), control=True)
    while True:
        ch, _, mid, payload = p.receive()
        if mid == 6:
            break
    disc = decode(payload)
    channels = {}
    for raw in disc.get(1, []):
        s = decode(raw)
        cid = s[1][0]
        if 3 in s:
            sink = decode(s[3][0])
            if 4 in sink:
                v = decode(sink[4][0])
                channels["video"] = cid
                log("video", "resolution", v.get(1, [0])[0], "height_margin", v.get(4, [0])[0], "density", v.get(5, [0])[0])
            else:
                kind = {1: "guidance", 2: "system", 3: "media"}.get(sink.get(2, [0])[0], "?")
                a = decode(sink[3][0])
                channels[kind] = cid
                log("audio", kind, a[1][0], "Hz", a[3][0], "ch")
        elif 4 in s:
            channels["input"] = cid
            keys = packed(decode(s[4][0])[1][0])
            log("input keys", ",".join(str(k) for k in keys))
        elif 5 in s:
            channels["mic"] = cid
        elif 2 in s:
            channels["sensor"] = cid
    name = decode(disc.get(16, [b""])[0]) if 16 in disc else {}
    log("display name", disc.get(14, [b"?"])[0].decode() if 14 in disc else "?")
    log("channels", " ".join(sorted(channels)))

    pending_acks = {"video": 0, "media": 0}

    def reader():
        try:
            while not stop_event.is_set():
                ch, control, mid, payload = p.receive()
                if ch == 0 and mid == 11:                       # ping request
                    p.send(0, 12, fint(1, decode(payload)[1][0]), control=True, encrypted=False)
                elif ch == 0 and mid == 12:
                    pass
                elif ch == 0 and mid == 16:
                    log("bye response")
                elif ch == 0 and mid == 15:
                    log("bye request from head unit, reason", decode(payload).get(1, [0])[0])
                    p.send(0, 16, b"", control=True)
                elif control and mid == 8:
                    log("channel open", ch, "status", decode(payload).get(1, [0])[0])
                elif ch == channels.get("video") and mid == 32771:
                    log("video config status", decode(payload)[1][0])
                elif ch == channels.get("video") and mid == 32776:
                    log("video focus", decode(payload)[1][0])
                elif mid == 32772:
                    k = "video" if ch == channels.get("video") else "media"
                    pending_acks[k] += 1
                elif ch == channels.get("input") and mid == 32771:
                    log("key binding status", decode(payload)[1][0])
                elif ch == channels.get("input") and mid == 32769:
                    r = decode(payload)
                    if 4 in r:
                        k = decode(decode(r[4][0])[1][0])
                        log("key", k[1][0], "down" if k[2][0] else "up")
                    if 6 in r:
                        rel = decode(decode(r[6][0])[1][0])
                        d = rel[2][0]
                        log("rotary", d - (1 << 64) if d >= 1 << 63 else d)
                elif ch == channels.get("sensor") and mid == 32770:
                    log("sensor response", decode(payload)[1][0])
                elif ch == channels.get("sensor") and mid == 32771:
                    b = decode(payload)
                    if 10 in b:
                        log("night", decode(b[10][0]).get(1, [0])[0])
                    if 13 in b:
                        log("driving status", decode(b[13][0])[1][0])
                elif ch == channels.get("audio") or mid == 32771:
                    pass
        except Exception as e:      # connection closed
            if not stop_event.is_set():
                log("reader stopped:", e)

    threading.Thread(target=reader, daemon=True).start()

    for kind in ("video", "media", "input", "sensor"):
        p.send(channels[kind], 7, fint(1, 0) + fint(2, channels[kind]), control=True)
    time.sleep(0.3)
    p.send(channels["input"], 32770, fbytes(1, b"".join(varint(k) for k in (19, 20, 21, 22, 23, 4, 84, 65536))))
    p.send(channels["sensor"], 32769, fint(1, 10) + fint(2, 0))      # night mode
    p.send(channels["sensor"], 32769, fint(1, 13) + fint(2, 0))      # driving status
    p.send(channels["video"], 32768, fint(1, 3))                     # setup: H.264
    p.send(channels["media"], 32768, fint(1, 1))                     # setup: PCM
    time.sleep(0.3)
    p.send(channels["video"], 32769, fint(1, 1) + fint(2, 0))        # start
    p.send(channels["media"], 32769, fint(1, 2) + fint(2, 0))
    log("streaming")

    with open(video_file, "rb") as f:
        stream = f.read()
    units = [b"\x00\x00\x00\x01\x09" + u for u in stream.split(b"\x00\x00\x00\x01\x09") if u]
    ts = 0
    pcm = b"\x00\x00" * 2 * 960      # 20 ms of silence, 48 kHz stereo
    while not stop_event.is_set():
        for u in units:
            if stop_event.is_set():
                break
            ts += 33333
            p.send(channels["video"], 0, struct.pack(">Q", ts) + u)
            p.send(channels["media"], 0, struct.pack(">Q", ts) + pcm)
            time.sleep(1 / 30)
        log("acks video", pending_acks["video"], "media", pending_acks["media"])
    p.send(0, 15, fint(1, 1), control=True)                          # bye: user selection
    log("bye sent")
    time.sleep(0.5)
    p.sock.close()


stop = threading.Event()
log("ready")
while True:
    for name in ("start", "bye"):
        path = os.path.join(trigger_dir, name)
        if os.path.exists(path):
            os.remove(path)
            log("step", name)
            if name == "start":
                def run():
                    try:
                        session(stop)
                    except Exception as e:
                        log("session failed:", repr(e))
                threading.Thread(target=run, daemon=True).start()
            else:
                stop.set()
    time.sleep(0.05)
