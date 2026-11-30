#!/usr/bin/python3
"""Fake BlueZ, oFono and obexd for testing rt3ui without a phone.

Serves on two private D-Bus buses (the "system" one for BlueZ and oFono, the
"session" one for obexd) the parts of their APIs that BluezPhone uses, with a
connected phone, contacts, call history, SMS, a music player and calls.
Everything rt3ui asks for is appended to the log file, so a test can check it.

Usage: fake_bluetooth.py SYSTEM_BUS_ADDRESS SESSION_BUS_ADDRESS LOG_FILE
Environment: FAKE_TRIGGER_DIR - the test creates "incoming" or "sms" there to ring in a call
or deliver a new SMS (the file is removed when handled).
"""

import os
import sys
import tempfile

import dbus
import dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib

PROPS = "org.freedesktop.DBus.Properties"
ADDRESS = "AA:BB:CC:DD:EE:FF"
DEV = "/org/bluez/hci0/dev_AA_BB_CC_DD_EE_FF"
MODEM = "/hfp/org/bluez/hci0/dev_AA_BB_CC_DD_EE_FF"

system_addr, session_addr, log_path = sys.argv[1:4]


def log(*parts):
    with open(log_path, "a", encoding="utf-8") as f:
        f.write(" ".join(str(p) for p in parts) + "\n")


class PropObject(dbus.service.Object):
    """Object with org.freedesktop.DBus.Properties over self.props[iface][name]."""

    def __init__(self, conn, path, props):
        super().__init__(conn, path)
        self.props = props

    @dbus.service.method(PROPS, in_signature="ss", out_signature="v")
    def Get(self, iface, name):
        return self.props[iface][name]

    @dbus.service.method(PROPS, in_signature="s", out_signature="a{sv}")
    def GetAll(self, iface):
        return self.props.get(iface, {})

    @dbus.service.method(PROPS, in_signature="ssv")
    def Set(self, iface, name, value):
        log("Set", self._object_path, iface, name, bool(value) if isinstance(value, dbus.Boolean) else value)
        self.props.setdefault(iface, {})[name] = value
        self.PropertiesChanged(iface, {name: value}, [])

    @dbus.service.signal(PROPS, signature="sa{sv}as")
    def PropertiesChanged(self, iface, changed, invalidated):
        pass


# ---------------------------------------------------------------- BlueZ

class BluezRoot(dbus.service.Object):
    def __init__(self, conn, objects):
        super().__init__(conn, "/")
        self.objects = objects

    @dbus.service.method("org.freedesktop.DBus.ObjectManager", out_signature="a{oa{sa{sv}}}")
    def GetManagedObjects(self):
        return {path: obj.props for path, obj in self.objects.items()}

    @dbus.service.signal("org.freedesktop.DBus.ObjectManager", signature="oa{sa{sv}}")
    def InterfacesAdded(self, path, interfaces):
        pass


class AgentManager(dbus.service.Object):
    @dbus.service.method("org.bluez.AgentManager1", in_signature="os")
    def RegisterAgent(self, path, capability):
        log("RegisterAgent", path, capability)

    @dbus.service.method("org.bluez.AgentManager1", in_signature="o")
    def RequestDefaultAgent(self, path):
        log("RequestDefaultAgent", path)


TRACKS = [("Песен от телефона", "Изпълнител А", 200000), ("Втора песен", "Изпълнител Б", 180000)]


class Player(PropObject):
    def __init__(self, conn, path):
        self.index = 0
        super().__init__(conn, path, {"org.bluez.MediaPlayer1": {}})
        self.show(True)

    def show(self, playing):
        title, artist, duration = TRACKS[self.index]
        track = dbus.Dictionary({"Title": title, "Artist": artist, "Album": "Албум",
                                 "Duration": dbus.UInt32(duration)}, signature="sv")
        self.props["org.bluez.MediaPlayer1"] = {
            "Status": "playing" if playing else "paused",
            "Track": track,
            "Position": dbus.UInt32(30000),
            "Device": dbus.ObjectPath(DEV),
        }
        self.PropertiesChanged("org.bluez.MediaPlayer1", self.props["org.bluez.MediaPlayer1"], [])

    @dbus.service.method("org.bluez.MediaPlayer1")
    def Play(self):
        log("Player.Play")
        self.show(True)

    @dbus.service.method("org.bluez.MediaPlayer1")
    def Pause(self):
        log("Player.Pause")
        self.show(False)

    @dbus.service.method("org.bluez.MediaPlayer1")
    def Next(self):
        log("Player.Next")
        self.index = (self.index + 1) % len(TRACKS)
        self.show(True)

    @dbus.service.method("org.bluez.MediaPlayer1")
    def Previous(self):
        log("Player.Previous")
        self.index = (self.index - 1) % len(TRACKS)
        self.show(True)


# ---------------------------------------------------------------- oFono

class OfonoManager(dbus.service.Object):
    @dbus.service.method("org.ofono.Manager", out_signature="a(oa{sv})")
    def GetModems(self):
        return [(dbus.ObjectPath(MODEM), {"Type": "hfp", "Online": True, "Serial": ADDRESS, "Name": "Тест"})]


class VoiceCall(dbus.service.Object):
    def __init__(self, conn, path, manager, props):
        super().__init__(conn, path)
        self.path = path
        self.manager = manager
        self.props = props

    def set_state(self, state):
        self.props["State"] = state
        self.PropertyChanged("State", state)

    @dbus.service.method("org.ofono.VoiceCall", out_signature="a{sv}")
    def GetProperties(self):
        return self.props

    @dbus.service.method("org.ofono.VoiceCall")
    def Answer(self):
        log("Answer", self.path)
        self.set_state("active")

    @dbus.service.method("org.ofono.VoiceCall")
    def Hangup(self):
        log("Hangup", self.path)
        self.manager.remove(self)

    @dbus.service.signal("org.ofono.VoiceCall", signature="sv")
    def PropertyChanged(self, name, value):
        pass


class VoiceCallManager(dbus.service.Object):
    def __init__(self, conn):
        super().__init__(conn, MODEM)
        self.conn = conn
        self.calls = []
        self.counter = 0

    def add(self, number, state):
        self.counter += 1
        path = "%s/voicecall%02d" % (MODEM, self.counter)
        call = VoiceCall(self.conn, path, self, {"State": state, "LineIdentification": number, "Name": ""})
        self.calls.append(call)
        self.CallAdded(dbus.ObjectPath(path), call.props)
        return call

    def remove(self, call):
        self.calls.remove(call)
        call.remove_from_connection()
        self.CallRemoved(dbus.ObjectPath(call.path))

    @dbus.service.method("org.ofono.VoiceCallManager", out_signature="a(oa{sv})")
    def GetCalls(self):
        return [(dbus.ObjectPath(c.path), c.props) for c in self.calls]

    @dbus.service.method("org.ofono.VoiceCallManager", in_signature="ss", out_signature="o")
    def Dial(self, number, hide):
        log("Dial", number, hide)
        call = self.add(number, "dialing")
        GLib.timeout_add(500, lambda: (call in self.calls and call.set_state("alerting")) and False)
        GLib.timeout_add(1000, lambda: (call in self.calls and call.set_state("active")) and False)
        return dbus.ObjectPath(call.path)

    @dbus.service.method("org.ofono.VoiceCallManager")
    def HangupAll(self):
        log("HangupAll")
        for c in list(self.calls):
            self.remove(c)

    @dbus.service.signal("org.ofono.VoiceCallManager", signature="oa{sv}")
    def CallAdded(self, path, props):
        pass

    @dbus.service.signal("org.ofono.VoiceCallManager", signature="o")
    def CallRemoved(self, path):
        pass


# ---------------------------------------------------------------- obexd

PHONEBOOK = (
    "BEGIN:VCARD\r\nVERSION:3.0\r\nFN:Мария Иванова\r\nTEL;TYPE=CELL:+359888123456\r\nEND:VCARD\r\n"
    "BEGIN:VCARD\r\nVERSION:2.1\r\nN;CHARSET=UTF-8;ENCODING=QUOTED-PRINTABLE:;=D0=9E=D1=84=D0=B8=D1=81\r\n"
    "TEL:029876543\r\nEND:VCARD\r\n"
    "BEGIN:VCARD\r\nVERSION:3.0\r\nFN:Иван Петров\r\nTEL:0877654321\r\nEND:VCARD\r\n"
)
CALL_HISTORY = (
    "BEGIN:VCARD\r\nVERSION:2.1\r\nN:\r\nTEL:029876543\r\nX-IRMC-CALL-DATETIME;MISSED:20261106T101200\r\nEND:VCARD\r\n"
    "BEGIN:VCARD\r\nVERSION:3.0\r\nFN:Мария Иванова\r\nTEL:+359888123456\r\n"
    "X-IRMC-CALL-DATETIME;TYPE=RECEIVED:20261106T140500\r\nEND:VCARD\r\n"
)


class Transfer(PropObject):
    """Starts "active", becomes "complete" shortly after, then disappears like in obexd."""

    def __init__(self, conn, path):
        super().__init__(conn, path, {"org.bluez.obex.Transfer1": {"Status": "active"}})
        GLib.timeout_add(400, self.complete)

    def complete(self):
        self.props["org.bluez.obex.Transfer1"]["Status"] = "complete"
        GLib.timeout_add(1500, lambda: self.remove_from_connection() and False)
        return False


class Message(PropObject):
    pass


class Session(dbus.service.Object):
    def __init__(self, conn, path, target, owner):
        super().__init__(conn, path)
        self.conn = conn
        self.path = path
        self.target = target
        self.owner = owner
        self.selected = None
        self.transfers = 0
        self.messages = {}       # folder -> {path: Message}

    def new_transfer(self):
        self.transfers += 1
        return Transfer(self.conn, "%s/transfer%d" % (self.path, self.transfers))

    # PBAP
    @dbus.service.method("org.bluez.obex.PhonebookAccess1", in_signature="ss")
    def Select(self, location, phonebook):
        log("Select", location, phonebook)
        self.selected = phonebook

    @dbus.service.method("org.bluez.obex.PhonebookAccess1", in_signature="sa{sv}", out_signature="oa{sv}")
    def PullAll(self, target, filters):
        data = PHONEBOOK if self.selected == "pb" else CALL_HISTORY
        fd, name = tempfile.mkstemp(prefix="fake-pb-", suffix=".vcf")
        with os.fdopen(fd, "w", encoding="utf-8") as f:
            f.write(data)
        transfer = self.new_transfer()
        log("PullAll", self.selected)
        return dbus.ObjectPath(transfer._object_path), {"Filename": name, "Size": dbus.UInt64(len(data))}

    # MAP
    def add_message(self, folder, number, name, text, timestamp, read, me=False):
        box = self.messages.setdefault(folder, {})
        path = "%s/message%d" % (self.path, sum(len(b) for b in self.messages.values()) + 1)
        props = {"Subject": text, "Timestamp": timestamp, "Read": read, "Type": "sms-gsm"}
        if me:
            props.update({"Recipient": name, "RecipientAddress": number})
        else:
            props.update({"Sender": name, "SenderAddress": number})
        box[path] = Message(self.conn, path, {"org.bluez.obex.Message1": props})

    @dbus.service.method("org.bluez.obex.MessageAccess1", in_signature="s")
    def SetFolder(self, folder):
        log("SetFolder", folder)

    @dbus.service.method("org.bluez.obex.MessageAccess1", in_signature="sa{sv}", out_signature="a{oa{sv}}")
    def ListMessages(self, folder, filters):
        box = self.messages.get(folder, {})
        return {dbus.ObjectPath(p): m.props["org.bluez.obex.Message1"] for p, m in box.items()}

    @dbus.service.method("org.bluez.obex.MessageAccess1", in_signature="ssa{sv}", out_signature="oa{sv}")
    def PushMessage(self, sourcefile, folder, args):
        with open(sourcefile, encoding="utf-8") as f:
            body = f.read()
        log("PushMessage", folder, body.replace("\r\n", "|"))
        self.transfers += 1
        # no transfer object: like a finished upload that obexd already removed
        return dbus.ObjectPath("%s/transfer%d" % (self.path, self.transfers)), {"Size": dbus.UInt64(len(body))}


class ObexClient(dbus.service.Object):
    def __init__(self, conn):
        super().__init__(conn, "/org/bluez/obex")
        self.conn = conn
        self.count = 0
        self.map_session = None

    @dbus.service.method("org.bluez.obex.Client1", in_signature="sa{sv}", out_signature="o")
    def CreateSession(self, destination, args):
        self.count += 1
        target = str(args.get("Target", ""))
        log("CreateSession", destination, target)
        session = Session(self.conn, "/org/bluez/obex/client/session%d" % self.count, target, self)
        if target.upper() == "MAP":
            session.add_message("inbox", "+359888123456", "Мария Иванова", "Ще купиш ли хляб?", "20261106T142100", False)
            session.add_message("inbox", "0877654321", "", "Срещата е в 16:00.", "20261106T134700", True)
            session.add_message("sent", "+359888123456", "Мария Иванова", "Да, ще мина.", "20261106T142300", True, me=True)
            self.map_session = session
        return dbus.ObjectPath(session.path)

    @dbus.service.method("org.bluez.obex.Client1", in_signature="o")
    def RemoveSession(self, path):
        log("RemoveSession", path)


def main():
    DBusGMainLoop(set_as_default=True)
    system = dbus.bus.BusConnection(system_addr)
    ofono = dbus.bus.BusConnection(system_addr)     # second connection: oFono also has an object at "/"
    session = dbus.bus.BusConnection(session_addr)

    objects = {}
    root = BluezRoot(system, objects)
    objects["/org/bluez/hci0"] = PropObject(system, "/org/bluez/hci0", {"org.bluez.Adapter1": {
        "Address": "11:22:33:44:55:66", "Alias": "RT3", "Powered": True, "Discoverable": False,
        "Pairable": False, "DiscoverableTimeout": dbus.UInt32(180)}})
    objects[DEV] = PropObject(system, DEV, {
        "org.bluez.Device1": {"Address": ADDRESS, "Alias": "Тест телефон", "Connected": True,
                              "Paired": True, "Trusted": False},
        "org.bluez.Battery1": {"Percentage": dbus.Byte(64)}})
    objects[DEV + "/player0"] = Player(system, DEV + "/player0")
    AgentManager(system, "/org/bluez")
    system.request_name("org.bluez")

    OfonoManager(ofono, "/")
    calls = VoiceCallManager(ofono)
    ofono.request_name("org.ofono")

    client = ObexClient(session)
    session.request_name("org.bluez.obex")

    trigger_dir = os.environ.get("FAKE_TRIGGER_DIR")

    def check_triggers():
        def take(name):
            path = os.path.join(trigger_dir, name)
            if os.path.exists(path):
                os.remove(path)
                return True
            return False
        if take("incoming"):
            log("IncomingCall")
            calls.add("0888123456", "incoming")
        if take("sms") and client.map_session:
            client.map_session.add_message("inbox", "0877654321", "", "Ново: тръгвам след 5 минути.",
                                           "20261106T150000", False)
            log("NewSms")
        return True

    if trigger_dir:
        GLib.timeout_add(200, check_triggers)

    log("ready")
    GLib.MainLoop().run()


if __name__ == "__main__":
    main()
