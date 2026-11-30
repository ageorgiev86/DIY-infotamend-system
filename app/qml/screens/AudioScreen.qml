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

    // ---------------- radio ----------------
    Item {
        anchors.fill: parent
        anchors.margins: 14
        visible: Audio.isRadio

        Card {
            id: radioCard
            width: parent.width
            height: parent.height - presetRow.height - 12

            Rectangle {
                id: fmBox
                x: 22; anchors.verticalCenter: parent.verticalCenter
                width: 110; height: 110; radius: 16; color: Theme.raised
                Column {
                    anchors.centerIn: parent
                    Text { anchors.horizontalCenter: parent.horizontalCenter; text: "FM"; color: Theme.accent; font.family: Theme.font; font.pixelSize: 30; font.bold: true }
                    Text { anchors.horizontalCenter: parent.horizontalCenter; text: Audio.bands[Audio.band]; color: Theme.sub; font.family: Theme.font; font.pixelSize: 15; font.weight: Font.DemiBold }
                }
            }

            Column {
                anchors.left: fmBox.right; anchors.leftMargin: 22
                anchors.verticalCenter: parent.verticalCenter
                spacing: 8
                Row {
                    spacing: 8
                    Text { id: freqText; text: Audio.fmtFreq(Audio.freq); color: Theme.fg; font.family: Theme.font; font.pixelSize: 54; font.bold: true }
                    Text { text: "MHz"; color: Theme.sub; font.family: Theme.font; font.pixelSize: 20; anchors.baseline: freqText.baseline }
                }
                Text {
                    text: Radio.scanning ? "Търсене на станции…" : Radio.seeking ? "Търсене…"
                        : (Audio.stationName(Audio.freq) || (Radio.bars >= 2 ? "станция без RDS" : "няма станция")) + (Audio.playing ? "" : " · пауза")
                    color: Theme.fg; font.family: Theme.font; font.pixelSize: 24; font.weight: Font.DemiBold
                }
                Text {
                    width: screen.width - 330; elide: Text.ElideRight
                    text: !Radio.available ? "Тунерът не отговаря: " + Radio.status
                        : Radio.seeking ? "" : Radio.radioText || (Radio.bars >= 2 ? "" : "Търсете с ◄◄ ►► или въртете копчето")
                    color: Theme.sub; font.family: Theme.font; font.pixelSize: 14
                }
            }

            Column {
                anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 18
                spacing: 4
                Text { anchors.right: parent.right; text: "Сигнал" + (Radio.stereo && !Radio.seeking ? " · стерео" : ""); color: Theme.sub; font.family: Theme.font; font.pixelSize: 13 }
                Row {
                    anchors.right: parent.right
                    spacing: 3
                    Repeater {
                        model: 5
                        Rectangle {
                            required property int index
                            anchors.bottom: parent.bottom
                            width: 6; height: 9 + index * 3; radius: 2
                            color: index < (Radio.seeking ? 0 : Radio.bars) ? Theme.ok : "#2A3442"
                        }
                    }
                }
            }
        }

        Row {
            id: presetRow
            anchors.bottom: parent.bottom
            width: parent.width; height: 74
            spacing: 8
            Repeater {
                model: Audio.presets[Audio.band]
                Card {
                    required property real modelData
                    required property int index
                    width: (presetRow.width - 40) / 6; height: presetRow.height; radius: 12
                    focused: modelData > 0 && Math.abs(modelData - Audio.freq) < 0.05
                    Column {
                        anchors.centerIn: parent
                        spacing: 3
                        Kb { anchors.horizontalCenter: parent.horizontalCenter; text: String(index + 1) }
                        Text { anchors.horizontalCenter: parent.horizontalCenter; text: modelData < 0 ? "—" : Audio.fmtFreq(modelData); color: Theme.fg; font.family: Theme.font; font.pixelSize: 15; font.weight: Font.DemiBold }
                        Text { anchors.horizontalCenter: parent.horizontalCenter; text: modelData < 0 ? "празно" : Audio.stationName(modelData); color: Theme.sub; font.family: Theme.font; font.pixelSize: 11 }
                    }
                }
            }
        }
    }

    // ---------------- music ----------------
    Row {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 16
        visible: !Audio.isRadio

        Card {
            width: 230; height: parent.height
            Icon {
                anchors.centerIn: parent
                width: 96; height: 96; lineWidth: 1.4; color: Theme.accent
                path: "M9 18V5l12-2v13M3 18a3 3 0 1 0 6 0a3 3 0 1 0 -6 0M15 16a3 3 0 1 0 6 0a3 3 0 1 0 -6 0"
            }
        }

        Column {
            width: parent.width - 246; height: parent.height
            spacing: 14
            topPadding: 8
            Text { text: Audio.sourceLabel(Audio.source); color: Theme.sub; font.family: Theme.font; font.pixelSize: 14 }
            Text { width: parent.width; elide: Text.ElideRight; text: Audio.musicTitle; color: Theme.fg; font.family: Theme.font; font.pixelSize: 30; font.bold: true }
            Text { width: parent.width; elide: Text.ElideRight; text: Audio.musicArtist; color: Theme.sub; font.family: Theme.font; font.pixelSize: 18 }
            Rectangle {
                width: parent.width; height: 6; radius: 3; color: Theme.track
                Rectangle { width: Audio.musicDuration > 0 ? parent.width * Math.min(1, Audio.musicPosition / Audio.musicDuration) : 0; height: 6; radius: 3; color: Theme.accent }
            }
            Item {
                width: parent.width; height: 18
                visible: Audio.musicDuration > 0
                Text { text: Audio.mmss(Audio.musicPosition); color: Theme.sub; font.family: Theme.font; font.pixelSize: 14 }
                Text { anchors.right: parent.right; text: Audio.mmss(Audio.musicDuration); color: Theme.sub; font.family: Theme.font; font.pixelSize: 14 }
            }
            Row {
                spacing: 22
                Text { anchors.verticalCenter: parent.verticalCenter; text: "◄◄"; color: "#C5CDD8"; font.pixelSize: 22 }
                Card {
                    width: 64; height: 64; radius: 32; focused: true
                    Text { anchors.centerIn: parent; text: Audio.musicPlaying ? "❚❚" : "▶"; color: Theme.fg; font.pixelSize: 24 }
                }
                Text { anchors.verticalCenter: parent.verticalCenter; text: "►►"; color: "#C5CDD8"; font.pixelSize: 22 }
                Text { visible: !Audio.isBluetooth; anchors.verticalCenter: parent.verticalCenter; text: "Песен " + (Audio.track + 1) + " от " + Audio.tracks.length; color: Theme.sub; font.family: Theme.font; font.pixelSize: 14 }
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
