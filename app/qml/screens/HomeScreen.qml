import QtQuick
import Rt3Ui

// Home: six tiles, moved with the arrows or the centre knob, opened with OK.
ScreenBase {
    id: screen
    title: "Начало"
    hints: [
        { k: "▲▼◄►", t: "избор" },
        { k: "OK", t: "отвори" },
        { t: "или директно с NAV, AUDIO, TEL, TRIP, CLIM" }
    ]

    signal open(string screenId)

    property int focusIndex: 0
    readonly property int unread: Phone.conversations.filter(c => c.unread).length

    readonly property var tiles: [
        { id: "nav", t: "Навигация", k: "NAV", s: ({ off: "Android Auto", waiting: "Android Auto · очаква телефона", handshake: "Android Auto · свързва се", joining: "Android Auto · свързва се", connected: "Android Auto · " + (AndroidAuto.phone || "телефон"), paused: "Android Auto · спрян", error: "Android Auto · няма връзка" })[AndroidAuto.state],
          icon: "M3 11 22 2l-9 19-2-8z" },
        { id: "audio", t: "Аудио", k: "AUDIO", s: Audio.nowPlaying() + ((Audio.isRadio ? Audio.playing : Audio.musicPlaying) ? "" : " · пауза"),
          icon: "M9 18V5l12-2v13M3 18a3 3 0 1 0 6 0a3 3 0 1 0 -6 0M15 16a3 3 0 1 0 6 0a3 3 0 1 0 -6 0" },
        { id: "phone", t: "Телефон", k: "TEL", s: Phone.connected ? Phone.deviceName + " · свързан" : "няма свързан телефон", ok: Phone.connected,
          icon: "M5 4h4l2 5-2.5 1.5a11 11 0 0 0 5 5L15 13l5 2v4a2 2 0 0 1-2 2A16 16 0 0 1 3 6a2 2 0 0 1 2-2" },
        { id: "messages", t: "Съобщения", k: "︽", s: screen.unread > 0 ? screen.unread + " нови" : "няма нови", accent: screen.unread > 0,
          icon: "M21 15a2 2 0 0 1-2 2H7l-4 4V5a2 2 0 0 1 2-2h14a2 2 0 0 1 2 2z" },
        { id: "vehicle", t: "Автомобил", k: "TRIP", s: "Запас " + Car.vehicle.fuelRange + " км", warn: true,
          icon: "M3 16v-3.5L5.2 7.4A2 2 0 0 1 7 6.2h10a2 2 0 0 1 1.8 1.2L21 12.5V16a1 1 0 0 1-1 1h-1M5 17H4a1 1 0 0 1-1-1M9 17h6M3 12.5h18M5 17a2 2 0 1 0 4 0a2 2 0 1 0 -4 0M15 17a2 2 0 1 0 4 0a2 2 0 1 0 -4 0" },
        { id: "settings", t: "Настройки", k: "", s: "Светлини, врати, дисплей",
          icon: "M4 6h9M17 6h3M4 12h3M11 12h9M4 18h11M19 18h1M13 6a2 2 0 1 0 4 0a2 2 0 1 0 -4 0M7 12a2 2 0 1 0 4 0a2 2 0 1 0 -4 0M15 18a2 2 0 1 0 4 0a2 2 0 1 0 -4 0" }
    ]

    function handleKey(key, isLong) {
        let f = focusIndex
        switch (key) {
        case Rt3.Left: if (f % 3 > 0) f--; break
        case Rt3.Right: if (f % 3 < 2) f++; break
        case Rt3.Up: if (f >= 3) f -= 3; break
        case Rt3.Down: if (f < 3) f += 3; break
        case Rt3.RotR: f = (f + 1) % 6; break
        case Rt3.RotL: f = (f + 5) % 6; break
        case Rt3.Ok: screen.open(tiles[f].id); return true
        default: return false
        }
        focusIndex = f
        return true
    }

    Grid {
        anchors.fill: parent
        anchors.margins: 14
        columns: 3
        spacing: 12

        Repeater {
            model: screen.tiles
            Card {
                required property var modelData
                required property int index
                width: (parent.width - 24) / 3
                height: (parent.height - 12) / 2
                focused: index === screen.focusIndex

                Icon {
                    x: 18; y: 16; width: 40; height: 40
                    path: modelData.icon
                    color: parent.focused ? Theme.accent : "#C5CDD8"
                }
                Kb {
                    visible: modelData.k !== ""
                    text: modelData.k
                    anchors.right: parent.right; anchors.top: parent.top
                    anchors.margins: 16
                }
                Column {
                    anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
                    anchors.margins: 18
                    spacing: 4
                    Text { text: modelData.t; color: Theme.fg; font.family: Theme.font; font.pixelSize: 22; font.bold: true }
                    Text {
                        width: parent.width
                        text: modelData.s
                        elide: Text.ElideRight
                        color: modelData.warn ? Theme.warn : modelData.ok ? Theme.ok : modelData.accent ? Theme.accent : Theme.sub
                        font.family: Theme.font; font.pixelSize: 15
                    }
                }
            }
        }
    }
}
