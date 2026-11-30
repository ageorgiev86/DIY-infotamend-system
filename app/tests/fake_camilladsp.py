#!/usr/bin/python3
"""Fake CamillaDSP websocket server for testing rt3ui without the real engine.

Answers the commands rt3ui sends (GetConfigJson, SetConfigJson, SetVolume,
SetMute) with CamillaDSP's reply format, and checks every config it gets
against the CamillaDSP v4 rules rt3ui relies on: devices unchanged, known
filter types with valid parameters, pipeline steps that refer to defined
filters and mixers, channel counts that match through the pipeline.

The latest accepted config, volume and mute go to STATE_FILE as JSON, and
every command to the log, so a test script can check them.

Usage: fake_camilladsp.py PORT OUTPUT_CHANNELS STATE_FILE LOG_FILE
"""

import asyncio
import json
import sys

import websockets

port, outputs, state_path, log_path = int(sys.argv[1]), int(sys.argv[2]), sys.argv[3], sys.argv[4]

DEVICES = {
    "samplerate": 48000,
    "chunksize": 1024,
    "capture": {"type": "Alsa", "channels": 2, "device": "hw:Loopback,1", "format": "S32_LE"},
    "playback": {"type": "Alsa", "channels": outputs, "device": "hw:0", "format": "S32_LE"},
}
state = {"config": {"devices": DEVICES, "pipeline": []}, "volume": 0.0, "mute": False, "configs": 0}


def log(text):
    with open(log_path, "a", encoding="utf-8") as f:
        f.write(text + "\n")


def check(config):
    """Returns an error text, or None when the config is valid."""
    if config.get("devices") != DEVICES:
        return "devices changed"
    filters = config.get("filters", {})
    mixers = config.get("mixers", {})
    for name, f in filters.items():
        t, p = f.get("type"), f.get("parameters", {})
        if t == "Biquad":
            if p.get("type") != "Peaking" or not (0 < p.get("freq", 0) < 24000) or "q" not in p or "gain" not in p:
                return "bad Biquad " + name
        elif t == "Gain":
            if not -150 <= p.get("gain", 999) <= 150:
                return "bad Gain " + name
        elif t == "Loudness":
            if p.get("fader") not in ("Main", "Aux1", "Aux2", "Aux3", "Aux4"):
                return "bad Loudness fader"
            if not -100 <= p.get("reference_level", 999) <= 20:
                return "bad Loudness reference_level"
            if not (0 <= p.get("high_boost", 10) <= 20 and 0 <= p.get("low_boost", 10) <= 20):
                return "bad Loudness boost"
        else:
            return "unknown filter type %s" % t
    channels = DEVICES["capture"]["channels"]
    for step in config.get("pipeline", []):
        if step["type"] == "Mixer":
            mixer = mixers.get(step["name"])
            if mixer is None:
                return "undefined mixer " + step["name"]
            if mixer["channels"]["in"] != channels:
                return "mixer input %d does not match %d channels" % (mixer["channels"]["in"], channels)
            for m in mixer["mapping"]:
                if not 0 <= m["dest"] < mixer["channels"]["out"]:
                    return "mixer dest out of range"
                for s in m["sources"]:
                    if not 0 <= s["channel"] < channels:
                        return "mixer source out of range"
            channels = mixer["channels"]["out"]
        elif step["type"] == "Filter":
            for name in step["names"]:
                if name not in filters:
                    return "undefined filter " + name
            for ch in step.get("channels") or []:
                if not 0 <= ch < channels:
                    return "channel %d does not exist" % ch
        else:
            return "unknown step " + step["type"]
    if channels != DEVICES["playback"]["channels"]:
        return "pipeline ends with %d channels, playback has %d" % (channels, DEVICES["playback"]["channels"])
    return None


def save():
    with open(state_path, "w", encoding="utf-8") as f:
        json.dump(state, f, ensure_ascii=False, indent=1)


async def handler(websocket, path=None):
    try:
        await serve_client(websocket)
    except websockets.exceptions.ConnectionClosed:
        log("client gone")


async def serve_client(websocket):
    async for message in websocket:
        command = json.loads(message)
        if isinstance(command, str):
            name, value = command, None
        else:
            (name, value), = command.items()
        if name == "GetConfigJson":
            reply = {name: {"result": "Ok", "value": json.dumps(state["config"])}}
            log("GetConfigJson")
        elif name == "SetConfigJson":
            config = json.loads(value)
            error = check(config)
            if error:
                log("SetConfigJson REFUSED: " + error)
                reply = {name: {"result": "Error", "value": error}}
            else:
                state["config"] = config
                state["configs"] += 1
                log("SetConfigJson ok")
                reply = {name: {"result": "Ok"}}
        elif name == "SetVolume":
            state["volume"] = max(-150.0, min(50.0, float(value)))
            log("SetVolume %.2f" % state["volume"])
            reply = {name: {"result": "Ok"}}
        elif name == "SetMute":
            state["mute"] = bool(value)
            log("SetMute %s" % state["mute"])
            reply = {name: {"result": "Ok"}}
        else:
            log("unknown command " + name)
            reply = {name: {"result": "Error", "value": "unknown command"}}
        save()
        await websocket.send(json.dumps(reply))


async def main():
    save()
    async with websockets.serve(handler, "127.0.0.1", port):
        log("ready")
        await asyncio.Future()


asyncio.run(main())
