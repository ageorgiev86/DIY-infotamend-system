import QtQuick
import Rt3Ui

// Audio: FM radio or the music player, depending on the source (SOURCE key).
// Radio: ◄◄ ►► seek, knob / ◄► tune by 0.1 MHz, 1-6 presets (hold = store),
// BAND switches FM1-FM3, LIST shows the stations (hold LIST: scan the band again).
ScreenBase {
    id: screen
    title: "Аудио"

    property int listIndex: -1      // >= 0 while the station / track list is open

    hints: listIndex >= 0
        ? [{ k: "▲▼", t: "избор" }, { k: "OK", t: Audio.isRadio ? "слушай" : "пусни" }, { k: "ESC", t: "затвори" }]
        : Audio.isRadio
          ? [{ k: "◄◄ ►►", t: "търсене" }, { k: "◄►", t: "±0,1 MHz" }, { k: "1–6", t: "станция, задръж: запиши" }, { k: "LIST", t: "станции" }, { k: "♫", t: "звук" }]
          : [{ k: "OK", t: "пауза" }, { k: "◄►", t: "песен" }, { k: "LIST", t: "списък" }, { k: "SOURCE", t: "източник" }, { k: "♫", t: "звук" }]

    signal message(string title, string value)

    function toggleList() {
        if (listIndex >= 0) listIndex = -1
        else listIndex = Audio.isRadio ? Audio.stationIndex() : Audio.track
    }

    function handleKey(key, isLong) {
        const count = Audio.isRadio ? Audio.stations.length : Audio.tracks.length
        if (listIndex >= 0) {
            switch (key) {
            case Rt3.Up: case Rt3.RotL: listIndex = Math.max(0, listIndex - 1); return true
            case Rt3.Down: case Rt3.RotR: listIndex = Math.min(count - 1, listIndex + 1); return true
            case Rt3.Ok:
                if (count === 0) { listIndex = -1; return true }
                if (Audio.isRadio) Audio.tune(Audio.stations[listIndex].f)
                else Audio.setTrack(listIndex)
                Audio.playing = true
                listIndex = -1
                return true
            case Rt3.Esc: case Rt3.List: listIndex = -1; return true
            default: return true
            }
        }

        if (key === Rt3.List) {
            if (Audio.isRadio && isLong) {
                Audio.scanStations()
                screen.message("Радио", "търсене на всички станции")
            } else if (Audio.isBluetooth) screen.message("Музика", "песните се избират от телефона")
            else toggleList()
            return true
        }
        if (key === Rt3.Ok) { if (Audio.isRadio) Audio.playing = !Audio.playing; else Audio.togglePlay(); return true }

        if (Audio.isRadio) {
            const digit = key - Rt3.Digit1
            switch (key) {
            case Rt3.Left: case Rt3.RotL: Audio.tune(Audio.freq - 0.1); return true
            case Rt3.Right: case Rt3.RotR: Audio.tune(Audio.freq + 0.1); return true
            }
            if (digit >= 0 && digit < 6) {
                if (isLong) {
                    Audio.savePreset(digit)
                    screen.message("Радио", Audio.radioLabel() + " е записана на " + (digit + 1) + " (" + Audio.bands[Audio.band] + ")")
                } else {
                    const f = Audio.presets[Audio.band][digit]
                    if (f < 0) screen.message("Радио", "бутон " + (digit + 1) + " е празен, задръжте го за запис")
                    else { Audio.tune(f); Audio.playing = true }
                }
                return true
            }
            return false
        }

        switch (key) {
        case Rt3.Left: Audio.previous(); return true
        case Rt3.Right: Audio.next(); return true
        }
        return false
    }

    // sources on the left, as in the design picture (SOURCE moves between them)
    SideTabs {
        id: tabs
        x: 12; y: 12
        width: 128
        names: ["Радио", "Bluetooth", "USB", "Android"]
        icons: [
            "M12 13a1 1 0 1 0 0-2a1 1 0 1 0 0 2M8.5 15.5a5 5 0 0 1 0-7M15.5 8.5a5 5 0 0 1 0 7M12 13l-3 9M12 13l3 9",
            "m7 7 10 10-5 5V2l5 5L7 17",
            "M12 2v14M12 2l-3 3M12 2l3 3M7 9v3l5 3M17 7v4l-5 3M12 16a2 2 0 1 0 0 4a2 2 0 1 0 0-4",
            "M12 2 20 21 12 16.5 4 21z"
        ]
        current: Audio.source
        itemHeight: 52
    }

    readonly property real mainX: tabs.x + tabs.width + 12

    // ---------------- radio ----------------
    Item {
        x: screen.mainX; y: 12
        width: parent.width - x - 12; height: parent.height - 24
        visible: Audio.isRadio

        Card {
            id: radioCard
            width: parent.width - presetCol.width - 12
            height: parent.height

            Row {
                x: 18; y: 14
                spacing: 8
                Icon {
                    width: 22; height: 22; lineWidth: 2; color: Theme.accent
                    path: "M12 13a1 1 0 1 0 0-2a1 1 0 1 0 0 2M8.5 15.5a5 5 0 0 1 0-7M15.5 8.5a5 5 0 0 1 0 7M5.5 18.5a9 9 0 0 1 0-13M18.5 5.5a9 9 0 0 1 0 13"
                }
                Text { anchors.verticalCenter: parent.verticalCenter; text: "FM · " + Audio.bands[Audio.band]; color: Theme.sub; font.family: Theme.font; font.pixelSize: 15; font.weight: Font.DemiBold }
            }
            Column {
                anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 14
                spacing: 4
                Row {
                    anchors.right: parent.right
                    spacing: 3
                    Repeater {
                        model: 5
                        Rectangle {
                            required property int index
                            anchors.bottom: parent.bottom
                            width: 5; height: 7 + index * 3; radius: 2
                            color: index < (Radio.seeking ? 0 : Radio.bars) ? Theme.accent : "#22385A"
                        }
                    }
                }
                Text { anchors.right: parent.right; visible: Radio.stereo && !Radio.seeking; text: "стерео"; color: Theme.sub; font.family: Theme.font; font.pixelSize: 11 }
            }

            Column {
                anchors.horizontalCenter: parent.horizontalCenter
                y: 42
                spacing: 2
                Row {
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: 8
                    Text { id: freqText; text: Audio.fmtFreq(Audio.freq); color: Theme.fg; font.family: Theme.font; font.pixelSize: 64; font.bold: true }
                    Text { text: "MHz"; color: Theme.sub; font.family: Theme.font; font.pixelSize: 20; anchors.baseline: freqText.baseline }
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: Radio.scanning ? "Търсене на станции…" : Radio.seeking ? "Търсене…"
                        : (Audio.stationName(Audio.freq) || (Radio.bars >= 2 ? "станция без RDS" : "няма станция")) + (Audio.playing ? "" : " · пауза")
                    color: Theme.accent; font.family: Theme.font; font.pixelSize: 24; font.weight: Font.DemiBold
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: radioCard.width - 40; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight
                    text: !Radio.available ? "Тунерът не отговаря: " + Radio.status
                        : Radio.seeking ? "" : Radio.radioText || (Radio.bars >= 2 ? "" : "Търсете с ◄◄ ►► или въртете копчето")
                    color: Theme.sub; font.family: Theme.font; font.pixelSize: 13
                }
            }

            // level bars: move while the radio plays
            Row {
                id: spectrum
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: buttons.top; anchors.bottomMargin: 10
                height: 64
                spacing: 3
                property bool live: Audio.radioAudio && !Radio.seeking && Radio.bars >= 2
                property int frame: 0
                Timer { interval: 120; repeat: true; running: spectrum.live && spectrum.visible; onTriggered: spectrum.frame++ }
                Repeater {
                    model: 40
                    Rectangle {
                        required property int index
                        anchors.bottom: parent.bottom
                        width: 4; radius: 1
                        readonly property real env: Math.exp(-Math.pow((index - 20) / 13, 2))
                        height: spectrum.live
                            ? 4 + 58 * env * (0.35 + 0.65 * Math.abs(Math.sin(index * 1.7 + spectrum.frame * (0.5 + (index % 5) * 0.13))))
                            : 3
                        color: Theme.accent
                        opacity: 0.45 + 0.55 * env
                        Behavior on height { NumberAnimation { duration: 110 } }
                    }
                }
            }

            Row {
                id: buttons
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom; anchors.bottomMargin: 14
                spacing: 10
                Repeater {
                    model: [
                        { k: "◄◄", t: "" }, { k: "◄", t: "−0,1" }, { k: "►", t: "+0,1" }, { k: "►►", t: "" }
                    ]
                    Rectangle {
                        required property var modelData
                        width: 56; height: 40; radius: 10
                        color: Theme.raised; border.width: 1; border.color: Theme.cardLine
                        Text { anchors.centerIn: parent; text: modelData.k; color: Theme.fg; font.pixelSize: 16 }
                    }
                }
                Rectangle {
                    width: 128; height: 40; radius: 10
                    color: Theme.raised; border.width: 1; border.color: Theme.cardLine
                    Text { anchors.centerIn: parent; text: "★ Задръж 1–6"; color: Theme.fg; font.family: Theme.font; font.pixelSize: 14; font.weight: Font.DemiBold }
                }
            }
        }

        // the six stored stations, as a list on the right
        Column {
            id: presetCol
            anchors.right: parent.right
            width: 172; height: parent.height
            spacing: 6
            Repeater {
                model: Audio.presets[Audio.band]
                Card {
                    required property real modelData
                    required property int index
                    width: presetCol.width; height: (presetCol.height - 30) / 6; radius: 10
                    focused: modelData > 0 && Math.abs(modelData - Audio.freq) < 0.05
                    Text {
                        x: 12; anchors.verticalCenter: parent.verticalCenter
                        text: String(index + 1); color: parent.focused ? Theme.fg : Theme.accent
                        font.family: Theme.font; font.pixelSize: 18; font.bold: true
                    }
                    Column {
                        x: 36; anchors.verticalCenter: parent.verticalCenter
                        width: parent.width - 44
                        Text { width: parent.width; elide: Text.ElideRight; text: modelData < 0 ? "празно" : (Audio.stationName(modelData) || "FM"); color: Theme.fg; font.family: Theme.font; font.pixelSize: 14; font.weight: Font.DemiBold }
                        Text { text: modelData < 0 ? "задръжте за запис" : Audio.fmtFreq(modelData) + " MHz"; color: Theme.sub; font.family: Theme.font; font.pixelSize: 11 }
                    }
                }
            }
        }
    }

    // ---------------- music ----------------
    Card {
        id: musicCard
        x: screen.mainX; y: 12
        width: parent.width - x - 12; height: parent.height - 24
        visible: !Audio.isRadio

        // cover
        Rectangle {
            id: cover
            x: 18; anchors.verticalCenter: parent.verticalCenter
            width: Math.min(200, parent.height - 36); height: width; radius: 14
            gradient: Gradient {
                GradientStop { position: 0; color: "#173C74" }
                GradientStop { position: 1; color: "#081530" }
            }
            border.width: 1; border.color: Theme.cardLine
            Icon {
                anchors.centerIn: parent
                width: parent.width * 0.45; height: width; lineWidth: 1.4; color: Theme.accent
                path: "M9 18V5l12-2v13M3 18a3 3 0 1 0 6 0a3 3 0 1 0 -6 0M15 16a3 3 0 1 0 6 0a3 3 0 1 0 -6 0"
            }
        }

        Column {
            anchors.left: cover.right; anchors.leftMargin: 22
            anchors.right: parent.right; anchors.rightMargin: 20
            anchors.verticalCenter: parent.verticalCenter
            spacing: 10
            Text { text: Audio.sourceLabel(Audio.source); color: Theme.accent; font.family: Theme.font; font.pixelSize: 13; font.weight: Font.DemiBold }
            Text { width: parent.width; elide: Text.ElideRight; text: Audio.musicTitle; color: Theme.fg; font.family: Theme.font; font.pixelSize: 28; font.bold: true }
            Text { width: parent.width; elide: Text.ElideRight; text: Audio.musicArtist; color: Theme.sub; font.family: Theme.font; font.pixelSize: 17 }
            Item { width: 1; height: 4 }
            Rectangle {
                width: parent.width; height: 5; radius: 3; color: Theme.track
                Rectangle {
                    id: progress
                    width: Audio.musicDuration > 0 ? parent.width * Math.min(1, Audio.musicPosition / Audio.musicDuration) : 0
                    height: 5; radius: 3; color: Theme.accent
                }
                Rectangle {
                    visible: Audio.musicDuration > 0
                    x: progress.width - 6; anchors.verticalCenter: parent.verticalCenter
                    width: 12; height: 12; radius: 6; color: "#FFFFFF"
                    border.width: 3; border.color: Theme.accent
                }
            }
            Item {
                width: parent.width; height: 16
                visible: Audio.musicDuration > 0
                Text { text: Audio.mmss(Audio.musicPosition); color: Theme.sub; font.family: Theme.font; font.pixelSize: 13 }
                Text { anchors.right: parent.right; text: Audio.mmss(Audio.musicDuration); color: Theme.sub; font.family: Theme.font; font.pixelSize: 13 }
            }
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: 26
                Icon { anchors.verticalCenter: parent.verticalCenter; width: 30; height: 30; lineWidth: 2.2; color: Theme.fg; path: "M19 5v14L9 12zM6 5v14" }
                Card {
                    width: 62; height: 62; radius: 31; focused: true
                    Icon {
                        anchors.centerIn: parent; width: 28; height: 28; lineWidth: 2.6; color: Theme.fg
                        path: Audio.musicPlaying ? "M8 5v14M16 5v14" : "M8 5v14l11-7z"
                    }
                }
                Icon { anchors.verticalCenter: parent.verticalCenter; width: 30; height: 30; lineWidth: 2.2; color: Theme.fg; path: "M5 5v14l10-7zM18 5v14" }
            }
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: 24
                Row {
                    spacing: 6
                    Kb { anchors.verticalCenter: parent.verticalCenter; text: "LIST" }
                    Text { anchors.verticalCenter: parent.verticalCenter; text: Audio.isBluetooth ? "от телефона" : "Списък"; color: Theme.sub; font.family: Theme.font; font.pixelSize: 13 }
                }
                Text {
                    visible: !Audio.isBluetooth
                    anchors.verticalCenter: parent.verticalCenter
                    text: "Песен " + (Audio.track + 1) + " от " + Audio.tracks.length
                    color: Theme.sub; font.family: Theme.font; font.pixelSize: 13
                }
            }
        }
    }

    // ---------------- station / track list ----------------
    Rectangle {
        anchors.fill: parent
        visible: screen.listIndex >= 0
        color: "#C707090D"

        Card {
            anchors.centerIn: parent
            width: 440; height: listCol.height + 32
            Column {
                id: listCol
                x: 16; y: 16; width: parent.width - 32
                spacing: 4
                readonly property var items: Audio.isRadio ? Audio.stations : Audio.tracks
                readonly property int start: Math.max(0, Math.min(screen.listIndex - 2, items.length - 6))
                Text {
                    visible: Audio.isRadio && listCol.items.length === 0
                    text: Radio.scanning ? "Търсене на станции…" : "Няма намерени станции. Задръжте LIST за ново търсене."
                    color: Theme.fg; font.family: Theme.font; font.pixelSize: 16; wrapMode: Text.WordWrap; width: listCol.width
                }
                Text { text: Audio.isRadio ? "Станции" : "Списък с песни"; color: Theme.sub; font.family: Theme.font; font.pixelSize: 16; font.weight: Font.DemiBold; bottomPadding: 6 }
                Repeater {
                    model: listCol.items.slice(listCol.start, listCol.start + 6)
                    Card {
                        required property var modelData
                        required property int index
                        width: listCol.width; height: 44; radius: 12
                        focused: listCol.start + index === screen.listIndex
                        border.width: focused ? 3 : 0
                        color: focused ? Theme.focusBg : "transparent"
                        Text {
                            anchors.left: parent.left; anchors.leftMargin: 14; anchors.verticalCenter: parent.verticalCenter
                            text: Audio.isRadio ? (modelData.n || "без име") : modelData.t
                            color: Theme.fg; font.family: Theme.font; font.pixelSize: 18; font.weight: Font.DemiBold
                        }
                        Text {
                            anchors.right: parent.right; anchors.rightMargin: 14; anchors.verticalCenter: parent.verticalCenter
                            text: Audio.isRadio ? Audio.fmtFreq(modelData.f) + " MHz" : Audio.mmss(modelData.len)
                            color: Theme.sub; font.family: Theme.font; font.pixelSize: 15
                        }
                    }
                }
            }
        }
    }
}
