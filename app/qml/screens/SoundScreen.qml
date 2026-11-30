import QtQuick
import Rt3Ui

// Sound settings, opened with ♫; ♫ again moves to the next section.
// Equalizer: ◄► / knob band, ▲▼ ±1 dB, 1-5 preset, C flat.
// Balance: ◄► / knob left-right, ▲▼ front-rear, C centre.
// Loudness: ▲▼ row, OK on/off or next value, ◄► value.
ScreenBase {
    id: screen
    title: "Звук"

    property int tab: 0
    property int band: 0
    property int row: 0
    readonly property var tabNames: ["Еквалайзер", "Баланс", "Loudness"]
    readonly property var levels3: ["ниска", "средна", "висока"]
    readonly property var levels4: ["изкл.", "ниска", "средна", "висока"]

    hints: tab === 0 ? [{ k: "◄►", t: "лента" }, { k: "▲▼", t: "±1 dB" }, { k: "1–5", t: "профил" }, { k: "C", t: "нулирай" }, { k: "♫", t: "следващ раздел" }]
         : tab === 1 ? [{ k: "◄►", t: "ляво / дясно" }, { k: "▲▼", t: "предни / задни" }, { k: "C", t: "центрирай" }, { k: "♫", t: "следващ раздел" }]
         : [{ k: "▲▼", t: "избор" }, { k: "OK", t: "вкл./изкл." }, { k: "◄►", t: "стойност" }, { k: "♫", t: "следващ раздел" }]

    function nextTab() { tab = (tab + 1) % 3 }

    function handleKey(key, isLong) {
        if (tab === 0) {
            const preset = key - Rt3.Digit1
            switch (key) {
            case Rt3.Left: case Rt3.RotL: band = Math.max(0, band - 1); return true
            case Rt3.Right: case Rt3.RotR: band = Math.min(9, band + 1); return true
            case Rt3.Up: Audio.setBand(band, Audio.eq[band] + 1); return true
            case Rt3.Down: Audio.setBand(band, Audio.eq[band] - 1); return true
            case Rt3.C: Audio.applyPreset(0); return true
            }
            if (preset >= 0 && preset < Audio.eqPresets.length) { Audio.applyPreset(preset); return true }
            return false
        }
        if (tab === 1) {
            switch (key) {
            case Rt3.Left: case Rt3.RotL: Audio.balance = Math.max(-9, Audio.balance - 1); return true
            case Rt3.Right: case Rt3.RotR: Audio.balance = Math.min(9, Audio.balance + 1); return true
            case Rt3.Up: Audio.fader = Math.min(9, Audio.fader + 1); return true
            case Rt3.Down: Audio.fader = Math.max(-9, Audio.fader - 1); return true
            case Rt3.C: Audio.balance = 0; Audio.fader = 0; return true
            }
            return false
        }
        const step = key === Rt3.Right ? 1 : key === Rt3.Left ? -1 : 0
        switch (key) {
        case Rt3.Up: case Rt3.RotL: row = Math.max(0, row - 1); return true
        case Rt3.Down: case Rt3.RotR: row = Math.min(2, row + 1); return true
        case Rt3.Ok: case Rt3.Left: case Rt3.Right:
            if (row === 0) Audio.loudness = key === Rt3.Ok ? !Audio.loudness : step > 0
            else if (row === 1 && Audio.loudness) Audio.loudnessLevel = key === Rt3.Ok ? (Audio.loudnessLevel + 1) % 3 : Math.max(0, Math.min(2, Audio.loudnessLevel + step))
            else if (row === 2) Audio.speedVolume = key === Rt3.Ok ? (Audio.speedVolume + 1) % 4 : Math.max(0, Math.min(3, Audio.speedVolume + step))
            return true
        }
        return false
    }

    Item {
        anchors.fill: parent
        anchors.margins: 14

        Text {
            // where the sound goes: CamillaDSP with its outputs, or why not
            anchors.right: parent.right; anchors.verticalCenter: tabs.verticalCenter
            text: Dsp.connected ? "CamillaDSP · " + Dsp.outputs + (Dsp.outputs === 1 ? " изход" : " изхода") : Dsp.status
            color: Dsp.connected ? Theme.sub : Theme.warn
            font.family: Theme.font; font.pixelSize: 13
        }

        Row {
            id: tabs
            spacing: 6
            Repeater {
                model: screen.tabNames
                Card {
                    required property string modelData
                    required property int index
                    width: tabLabel.implicitWidth + 32; height: 38; radius: 10
                    focused: index === screen.tab
                    Text { id: tabLabel; anchors.centerIn: parent; text: modelData; color: parent.focused ? Theme.fg : Theme.sub; font.family: Theme.font; font.pixelSize: 15; font.weight: Font.DemiBold }
                }
            }
        }

        // ---------------- equalizer ----------------
        Item {
            id: eqView
            visible: screen.tab === 0
            anchors.top: tabs.bottom; anchors.topMargin: 10
            anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom

            readonly property real colW: width / 10
            readonly property real mid: 22 + 100
            readonly property real dbPx: 100 / 12

            Rectangle { y: eqView.mid; width: parent.width; height: 1; color: "#2A3442" }

            Canvas {
                id: curve
                anchors.fill: parent
                property var values: Audio.eq
                onValuesChanged: requestPaint()
                onWidthChanged: requestPaint()
                onPaint: {
                    const ctx = getContext("2d")
                    ctx.reset()
                    ctx.strokeStyle = "rgba(79,184,255,0.45)"
                    ctx.lineWidth = 2
                    ctx.beginPath()
                    for (let i = 0; i < 10; i++) {
                        const x = eqView.colW * i + eqView.colW / 2, y = eqView.mid - values[i] * eqView.dbPx
                        if (i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y)
                    }
                    ctx.stroke()
                }
            }

            Repeater {
                model: 10
                Item {
                    required property int index
                    readonly property int db: Audio.eq[index]
                    readonly property bool on: index === screen.band
                    x: eqView.colW * index; width: eqView.colW; height: 250

                    Rectangle {
                        visible: parent.on
                        x: 4; y: 2; width: parent.width - 8; height: parent.height - 4; radius: 10
                        color: Theme.focusBg; border.width: 3; border.color: Theme.accent
                        z: -1
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter; y: 2
                        text: (parent.db > 0 ? "+" : "") + parent.db
                        color: parent.on ? Theme.fg : Theme.sub; font.family: Theme.font; font.pixelSize: 13; font.bold: true
                    }
                    Rectangle { anchors.horizontalCenter: parent.horizontalCenter; y: 22; width: 6; height: 200; radius: 3; color: Theme.track }
                    Rectangle {
                        anchors.horizontalCenter: parent.horizontalCenter
                        y: Math.min(eqView.mid, eqView.mid - parent.db * eqView.dbPx)
                        width: 6; height: Math.abs(parent.db * eqView.dbPx); radius: 3; color: Theme.accent
                    }
                    Rectangle {
                        anchors.horizontalCenter: parent.horizontalCenter
                        y: eqView.mid - parent.db * eqView.dbPx - height / 2
                        width: parent.on ? 18 : 12; height: width; radius: width / 2; color: Theme.fg
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter; y: 228
                        text: Audio.eqFreqs[index]
                        color: parent.on ? Theme.fg : Theme.sub; font.family: Theme.font; font.pixelSize: 13; font.weight: Font.DemiBold
                    }
                }
            }

            Row {
                anchors.bottom: parent.bottom
                spacing: 6
                Text { text: "Профил:"; color: Theme.sub; font.family: Theme.font; font.pixelSize: 14; anchors.verticalCenter: parent.verticalCenter }
                Text { text: Audio.eqPreset; color: Theme.fg; font.family: Theme.font; font.pixelSize: 14; font.bold: true; anchors.verticalCenter: parent.verticalCenter }
            }
            Row {
                anchors.bottom: parent.bottom; anchors.right: parent.right
                spacing: 10
                Repeater {
                    model: Audio.eqPresets
                    Row {
                        required property var modelData
                        required property int index
                        spacing: 4
                        Kb { text: String(index + 1); anchors.verticalCenter: parent.verticalCenter }
                        Text { text: modelData.n; color: Theme.sub; font.family: Theme.font; font.pixelSize: 14; anchors.verticalCenter: parent.verticalCenter }
                    }
                }
            }
        }

        // ---------------- balance ----------------
        Item {
            visible: screen.tab === 1
            anchors.top: tabs.bottom; anchors.topMargin: 10
            anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom

            // car seen from above; the dot is where the sound is centred
            Item {
                id: carBox
                width: 300; height: 300
                anchors.verticalCenter: parent.verticalCenter

                function level(front, left) {
                    let l = 1
                    if (left && Audio.balance > 0) l *= 1 - Audio.balance / 10
                    if (!left && Audio.balance < 0) l *= 1 + Audio.balance / 10
                    if (front && Audio.fader < 0) l *= 1 + Audio.fader / 10
                    if (!front && Audio.fader > 0) l *= 1 - Audio.fader / 10
                    return l
                }

                Rectangle { x: 90; y: 10; width: 120; height: 280; radius: 30; color: Theme.raised; border.color: "#36414F"; border.width: 2 }
                Repeater {
                    model: [{ x: 82, y: 80, f: true, l: true }, { x: 218, y: 80, f: true, l: false },
                            { x: 82, y: 220, f: false, l: true }, { x: 218, y: 220, f: false, l: false }]
                    Rectangle {
                        required property var modelData
                        readonly property real lv: carBox.level(modelData.f, modelData.l)
                        width: 12 + lv * 24; height: width; radius: width / 2
                        x: modelData.x - width / 2; y: modelData.y - height / 2
                        color: Theme.accent; opacity: 0.25 + lv * 0.6
                    }
                }
                Rectangle { x: 150 + Audio.balance * 9; y: 30; width: 1; height: 240; color: Theme.accent; opacity: 0.35 }
                Rectangle { x: 100; y: 150 - Audio.fader * 11; width: 100; height: 1; color: Theme.accent; opacity: 0.35 }
                Rectangle {
                    width: 22; height: 22; radius: 11; color: Theme.fg; border.width: 4; border.color: Theme.accent
                    x: 150 + Audio.balance * 9 - 11; y: 150 - Audio.fader * 11 - 11
                }
            }

            Column {
                anchors.left: carBox.right; anchors.leftMargin: 24; anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: 16
                Card {
                    width: parent.width; height: 76
                    Column {
                        anchors.left: parent.left; anchors.leftMargin: 16; anchors.verticalCenter: parent.verticalCenter
                        Text { text: "Баланс ляво / дясно"; color: Theme.sub; font.family: Theme.font; font.pixelSize: 13 }
                        Text {
                            text: Audio.balance === 0 ? "център" : Math.abs(Audio.balance) + (Audio.balance > 0 ? " вдясно" : " вляво")
                            color: Theme.fg; font.family: Theme.font; font.pixelSize: 26; font.bold: true
                        }
                    }
                }
                Card {
                    width: parent.width; height: 76
                    Column {
                        anchors.left: parent.left; anchors.leftMargin: 16; anchors.verticalCenter: parent.verticalCenter
                        Text { text: "Предни / задни колони"; color: Theme.sub; font.family: Theme.font; font.pixelSize: 13 }
                        Text {
                            text: Audio.fader === 0 ? "център" : Math.abs(Audio.fader) + (Audio.fader > 0 ? " напред" : " назад")
                            color: Theme.fg; font.family: Theme.font; font.pixelSize: 26; font.bold: true
                        }
                    }
                }
                Text { text: "Кръгчетата показват колко силно свири всяка колона."; color: Theme.sub; font.family: Theme.font; font.pixelSize: 14 }
            }
        }

        // ---------------- loudness ----------------
        Column {
            visible: screen.tab === 2
            anchors.top: tabs.bottom; anchors.topMargin: 10
            anchors.left: parent.left; anchors.right: parent.right
            spacing: 10

            Repeater {
                model: [
                    { l: "Тонкомпенсация (Loudness)", d: "засилва басите и високите при тихо слушане" },
                    { l: "Сила на тонкомпенсацията", d: "колко да се засилват" },
                    { l: "Сила на звука според скоростта", d: "по-силно при по-голяма скорост (скоростта идва от колата)" }
                ]
                Card {
                    required property var modelData
                    required property int index
                    width: parent.width; height: 76; radius: 14
                    focused: index === screen.row
                    Column {
                        anchors.left: parent.left; anchors.leftMargin: 18; anchors.verticalCenter: parent.verticalCenter
                        spacing: 3
                        Text { text: modelData.l; color: Theme.fg; font.family: Theme.font; font.pixelSize: 19; font.weight: Font.DemiBold }
                        Text { text: modelData.d; color: Theme.sub; font.family: Theme.font; font.pixelSize: 14 }
                    }
                    Rectangle {
                        visible: index === 0
                        anchors.right: parent.right; anchors.rightMargin: 18; anchors.verticalCenter: parent.verticalCenter
                        width: 56; height: 32; radius: 16; color: Audio.loudness ? Theme.accent : "#2F3A49"
                        Rectangle { y: 4; x: Audio.loudness ? 28 : 4; width: 24; height: 24; radius: 12; color: Audio.loudness ? "#07090D" : Theme.sub }
                    }
                    Text {
                        visible: index > 0
                        anchors.right: parent.right; anchors.rightMargin: 18; anchors.verticalCenter: parent.verticalCenter
                        text: "◄  " + (index === 1 ? screen.levels3[Audio.loudnessLevel] : screen.levels4[Audio.speedVolume]) + "  ►"
                        color: index === 1 && !Audio.loudness ? Theme.muted : Theme.fg
                        font.family: Theme.font; font.pixelSize: 19; font.bold: true
                    }
                }
            }
        }
    }
}
