import QtQuick
import Rt3Ui

// Home, as in the design picture: six tiles on top (◄► or the centre knob,
// OK opens), the car and a card with its main figures below.
ScreenBase {
    id: screen
    title: "Начало"
    hints: [
        { k: "◄► ↻", t: "избор" },
        { k: "OK", t: "отвори" },
        { t: "или директно с NAV, AUDIO, TEL, TRIP, CLIM" }
    ]

    signal open(string screenId)

    property int focusIndex: 0
    readonly property int unread: Phone.conversations.filter(c => c.unread).length
    readonly property var v: Car.vehicle

    function num(n) { return String(n).replace(/\B(?=(\d{3})+(?!\d))/g, " ") }

    readonly property var tiles: [
        { id: "radio", t: "Радио", s: Audio.isRadio ? Audio.fmtFreq(Audio.freq) + " MHz" : "FM",
          icon: "M12 13a1 1 0 1 0 0-2a1 1 0 1 0 0 2M8.5 15.5a5 5 0 0 1 0-7M15.5 8.5a5 5 0 0 1 0 7M5.5 18.5a9 9 0 0 1 0-13M18.5 5.5a9 9 0 0 1 0 13M12 13l-3 9M12 13l3 9M10 18h4" },
        { id: "music", t: "Музика", s: Audio.isRadio ? "USB · Bluetooth" : Audio.sources[Audio.source].split(" ·")[0],
          icon: "M9 18V5l12-2v13M3 18a3 3 0 1 0 6 0a3 3 0 1 0 -6 0M15 16a3 3 0 1 0 6 0a3 3 0 1 0 -6 0" },
        { id: "nav", t: "Навигация", s: ({ off: "Android Auto", waiting: "чака телефона", handshake: "свързва се", joining: "свързва се", connected: "свързан", projecting: "Android Auto", paused: "спрян", error: "няма връзка" })[AndroidAuto.state] || "Android Auto",
          icon: "M12 2 20 21 12 16.5 4 21z", fill: "#FF3B4E" },
        { id: "phone", t: "Телефон", s: screen.unread > 0 ? screen.unread + " нови съобщ." : Phone.connected ? "Bluetooth" : "няма телефон",
          accent: screen.unread > 0,
          icon: "M5 4h4l2 5-2.5 1.5a11 11 0 0 0 5 5L15 13l5 2v4a2 2 0 0 1-2 2A16 16 0 0 1 3 6a2 2 0 0 1 2-2" },
        { id: "vehicle", t: "Автомобил", s: "Запас " + screen.v.fuelRange + " км",
          icon: "M3 16v-3.5L5.2 7.4A2 2 0 0 1 7 6.2h10a2 2 0 0 1 1.8 1.2L21 12.5V16a1 1 0 0 1-1 1h-1M5 17H4a1 1 0 0 1-1-1M9 17h6M3 12.5h18M5 17a2 2 0 1 0 4 0a2 2 0 1 0 -4 0M15 17a2 2 0 1 0 4 0a2 2 0 1 0 -4 0" },
        { id: "settings", t: "Настройки", s: "",
          icon: "M12 15a3 3 0 1 0 0-6a3 3 0 1 0 0 6M19.4 15a1.7 1.7 0 0 0 .3 1.8l.1.1a2 2 0 1 1-2.8 2.8l-.1-.1a1.7 1.7 0 0 0-1.8-.3 1.7 1.7 0 0 0-1 1.5V21a2 2 0 1 1-4 0v-.1a1.7 1.7 0 0 0-1.1-1.5 1.7 1.7 0 0 0-1.8.3l-.1.1a2 2 0 1 1-2.8-2.8l.1-.1a1.7 1.7 0 0 0 .3-1.8 1.7 1.7 0 0 0-1.5-1H3a2 2 0 1 1 0-4h.1a1.7 1.7 0 0 0 1.5-1.1 1.7 1.7 0 0 0-.3-1.8l-.1-.1a2 2 0 1 1 2.8-2.8l.1.1a1.7 1.7 0 0 0 1.8.3H9a1.7 1.7 0 0 0 1-1.5V3a2 2 0 1 1 4 0v.1a1.7 1.7 0 0 0 1 1.5 1.7 1.7 0 0 0 1.8-.3l.1-.1a2 2 0 1 1 2.8 2.8l-.1.1a1.7 1.7 0 0 0-.3 1.8V9a1.7 1.7 0 0 0 1.5 1H21a2 2 0 1 1 0 4h-.1a1.7 1.7 0 0 0-1.5 1z" }
    ]

    function handleKey(key, isLong) {
        let f = focusIndex
        switch (key) {
        case Rt3.Left: case Rt3.Up: f = Math.max(0, f - 1); break
        case Rt3.Right: case Rt3.Down: f = Math.min(tiles.length - 1, f + 1); break
        case Rt3.RotR: f = (f + 1) % tiles.length; break
        case Rt3.RotL: f = (f + tiles.length - 1) % tiles.length; break
        case Rt3.Ok: screen.open(tiles[f].id); return true
        default: return false
        }
        focusIndex = f
        return true
    }

    Row {
        id: tileRow
        x: 12; y: 12
        width: parent.width - 24; height: 112
        spacing: 9

        Repeater {
            model: screen.tiles
            Card {
                required property var modelData
                required property int index
                width: (tileRow.width - 5 * tileRow.spacing) / 6
                height: tileRow.height
                focused: index === screen.focusIndex
                Icon {
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 12; width: 44; height: 44; lineWidth: 1.7
                    path: modelData.icon
                    color: modelData.fill ? modelData.fill : parent.focused ? "#FFFFFF" : "#CFE3FF"
                }
                Column {
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 62
                    width: parent.width - 8
                    Text {
                        width: parent.width; horizontalAlignment: Text.AlignHCenter
                        text: modelData.t; color: Theme.fg
                        font.family: Theme.font; font.pixelSize: 16; font.weight: Font.DemiBold
                    }
                    Text {
                        width: parent.width; horizontalAlignment: Text.AlignHCenter
                        visible: modelData.s !== ""
                        text: modelData.s; elide: Text.ElideRight
                        color: modelData.accent ? Theme.accent : Theme.sub
                        font.family: Theme.font; font.pixelSize: 12
                    }
                }
            }
        }
    }

    // the car (images/home-car.png: put a photo of your own car there)
    Image {
        id: car
        anchors.left: parent.left; anchors.leftMargin: 4
        anchors.top: tileRow.bottom; anchors.topMargin: 6
        anchors.bottom: parent.bottom; anchors.bottomMargin: 2
        width: info.x - 12
        source: "../images/home-car.png"
        fillMode: Image.PreserveAspectFit
        smooth: true; mipmap: true
    }

    Card {
        id: info
        anchors.right: parent.right; anchors.rightMargin: 12
        anchors.top: tileRow.bottom; anchors.topMargin: 16
        anchors.bottom: parent.bottom; anchors.bottomMargin: 12
        width: 250

        Column {
            x: 16; y: 10
            width: parent.width - 32
            spacing: 6
            Row {
                spacing: 10
                Text { text: "C5"; color: Theme.fg; font.family: Theme.font; font.pixelSize: 34; font.bold: true; font.italic: true }
                Text { anchors.baseline: parent.children[0].baseline; text: "Break · 2006"; color: Theme.sub; font.family: Theme.font; font.pixelSize: 14 }
            }
            Repeater {
                model: [
                    { l: "Моментен разход", v: screen.v.instant < 0 ? "– л/100 км" : screen.v.instant.toFixed(1).replace(".", ",") + " л/100 км",
                      i: "M4 21V5a2 2 0 0 1 2-2h6a2 2 0 0 1 2 2v16M3 21h12M14 9h2a2 2 0 0 1 2 2v5a1.5 1.5 0 0 0 3 0V8l-3-3M7 7h4" },
                    { l: "Пробег", v: screen.num(screen.v.odometer) + " км",
                      i: "M10 3 6 21M14 3l4 18M12 6v2M12 11v2M12 16v3" },
                    { l: "Обхват", v: screen.v.fuelRange + " км",
                      i: "M12 21s-6-5.5-6-11a6 6 0 0 1 12 0c0 5.5-6 11-6 11zM12 12a2 2 0 1 0 0-4a2 2 0 1 0 0 4" }
                ]
                Row {
                    required property var modelData
                    spacing: 10
                    Icon { width: 24; height: 24; lineWidth: 1.8; path: modelData.i; color: "#CFE3FF"; anchors.verticalCenter: parent.verticalCenter }
                    Column {
                        Text { text: modelData.l; color: Theme.sub; font.family: Theme.font; font.pixelSize: 12 }
                        Text { text: modelData.v; color: Theme.fg; font.family: Theme.font; font.pixelSize: 16; font.weight: Font.DemiBold }
                    }
                }
            }
        }
    }
}
