import QtQuick
import Rt3Ui

// Reverse camera with the parking sensors over it, or the parking sensors
// alone (front obstacle, or the "sensors only" view). It always covers the
// normal screens. The picture fills the screen; the car with the sensor zones
// sits small in the corner over it.
ScreenBase {
    id: overlay
    title: pdcOnly ? "Парктроник" : "Задна скорост"

    property int view: 0               // 0 standard, 1 wide angle, 2 sensors only
    property bool trajectory: true
    property bool beepMuted: false
    property bool manual: false        // opened with the eject key, not by reverse gear
    property bool forcePdc: false      // front obstacle while driving forward
    readonly property bool pdcOnly: forcePdc || view === 2
    readonly property var viewNames: ["стандартен изглед", "широк ъгъл", "само парктроник"]

    readonly property real rearClosest: closest(Car.pdcRear)
    readonly property var allClosest: {
        const f = closest(Car.pdcFront), r = closest(Car.pdcRear)
        if (f < 0 && r < 0) return null
        if (r < 0 || (f >= 0 && f < r)) return { d: f, side: "отпред" }
        return { d: r, side: "отзад" }
    }

    function closest(list) {
        let best = -1
        for (const d of list) if (d >= 0 && (best < 0 || d < best)) best = d
        return best
    }

    hints: forcePdc
        ? [{ t: "Показва се сам при препятствие отпред" }, { k: "VOL", t: "натисни: без сигнал" }, { k: "ESC", t: "скрий" }]
        : [{ t: manual ? "Камера ръчно" : "Включена задна скорост" }, { k: "◄►", t: "изглед" }, { k: "OK", t: "траектория" }, { k: "VOL", t: "натисни: без сигнал" }]

    function handleKey(key, isLong) {
        switch (key) {
        case Rt3.Left: view = (view + 2) % 3; return true
        case Rt3.Right: view = (view + 1) % 3; return true
        case Rt3.Ok: trajectory = !trajectory; return true
        default: return true      // nothing else gets through while parking
        }
    }

    Rectangle { anchors.fill: parent; color: Theme.bg }

    // ---- camera with the small car in the corner ----
    Item {
        anchors.fill: parent
        visible: !overlay.pdcOnly

        Rectangle {
            id: camera
            anchors.fill: parent
            color: "#151A21"
            clip: true

            CameraView {
                id: cameraView
                anchors.fill: parent
                active: overlay.visible && !overlay.pdcOnly
            }

            // distance lines and trajectory over the picture
            Canvas {
                anchors.fill: parent
                property bool traj: overlay.trajectory
                property bool ground: !cameraView.hasPicture
                onTrajChanged: requestPaint()
                onGroundChanged: requestPaint()
                onWidthChanged: requestPaint()
                onPaint: {
                    const ctx = getContext("2d")
                    ctx.reset()
                    // drawn in 600x400 units, kept in proportion and centred on the picture
                    const k = height / 400
                    if (ground) { ctx.fillStyle = "#1A2029"; ctx.fillRect(0, 150 * k, width, 250 * k) }
                    ctx.translate((width - 600 * k) / 2, 0)
                    ctx.scale(k, k)
                    ctx.lineCap = "round"
                    function seg(x1, y1, x2, y2, c, w) { ctx.strokeStyle = c; ctx.lineWidth = w; ctx.beginPath(); ctx.moveTo(x1, y1); ctx.lineTo(x2, y2); ctx.stroke() }
                    seg(140, 400, 170, 340, "#FF5A5F", 6); seg(460, 400, 430, 340, "#FF5A5F", 6)
                    seg(170, 340, 210, 260, "#FFD166", 6); seg(430, 340, 390, 260, "#FFD166", 6)
                    seg(210, 260, 250, 180, "#3DD68C", 6); seg(390, 260, 350, 180, "#3DD68C", 6)
                    seg(170, 340, 198, 340, "#FF5A5F", 5); seg(402, 340, 430, 340, "#FF5A5F", 5)
                    seg(210, 260, 232, 260, "#FFD166", 5); seg(368, 260, 390, 260, "#FFD166", 5)
                    seg(250, 180, 268, 180, "#3DD68C", 5); seg(332, 180, 350, 180, "#3DD68C", 5)
                    // dashed middle line, where the middle of the car goes
                    ctx.strokeStyle = "rgba(20,24,30,0.85)"; ctx.lineWidth = 3; ctx.lineCap = "butt"
                    ctx.setLineDash([9, 9])
                    ctx.beginPath(); ctx.moveTo(300, 372); ctx.lineTo(300, 186); ctx.stroke()
                    ctx.setLineDash([]); ctx.lineCap = "round"
                    if (traj) {
                        ctx.strokeStyle = "#4FB8FF"; ctx.lineWidth = 4
                        ctx.setLineDash([12, 9])
                        ctx.beginPath(); ctx.moveTo(190, 400); ctx.quadraticCurveTo(212, 270, 300, 196); ctx.stroke()
                        ctx.beginPath(); ctx.moveTo(410, 400); ctx.quadraticCurveTo(424, 280, 486, 206); ctx.stroke()
                    }
                }
            }

            Text {
                visible: !cameraView.hasPicture
                anchors.horizontalCenter: parent.horizontalCenter
                y: 70                          // above the distance lines
                width: parent.width - 60
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: cameraView.problem !== "" ? cameraView.problem : "Камерата се включва…"
                color: "#6B7688"; font.family: Theme.font; font.pixelSize: 16
            }

            // reminder, as in the factory systems
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                y: 18
                text: "Огледайте се около колата"
                color: "white"; style: Text.Outline; styleColor: "#B0000000"
                font.family: Theme.font; font.pixelSize: 15; font.weight: Font.DemiBold
            }

            Rectangle {
                x: 12; y: 52; height: 34; radius: 10; color: "#E60B0E13"
                width: camLabel.implicitWidth + 24
                Text {
                    id: camLabel
                    anchors.centerIn: parent
                    text: "Камера · " + overlay.viewNames[overlay.view] + (overlay.beepMuted ? " · без сигнал" : "")
                    color: Theme.fg; font.family: Theme.font; font.pixelSize: 14; font.weight: Font.DemiBold
                }
            }

            Rectangle {
                anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 12
                height: 44; radius: 12
                width: distText.implicitWidth + 28
                color: Car.pdcOff ? "#2A1E10" : overlay.rearClosest < 0 ? "#123222" : Theme.pdcColor(overlay.rearClosest)
                Text {
                    id: distText
                    anchors.centerIn: parent
                    text: Car.pdcOff ? "Парктроник изкл." : overlay.rearClosest < 0 ? "Свободно" : Theme.metres(overlay.rearClosest)
                    color: Car.pdcOff ? Theme.warn : overlay.rearClosest < 0 ? Theme.ok : "#07090D"
                    font.family: Theme.font; font.pixelSize: overlay.rearClosest < 0 || Car.pdcOff ? 16 : 26; font.bold: true
                }
            }
        }

        // small car with the sensor zones in the corner, over the picture
        Rectangle {
            id: side
            objectName: "parkingMiniCar"
            anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: 12
            width: 132; height: 238; radius: 14
            color: "#B30B0E13"
            PdcView {
                anchors.fill: parent; anchors.margins: 4
                front: Car.pdcFront; rear: Car.pdcRear; off: Car.pdcOff
                showPath: overlay.trajectory && Car.reverse
            }
        }
    }

    // ---- sensors only ----
    Item {
        anchors.fill: parent
        visible: overlay.pdcOnly

        Rectangle {
            anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom
            anchors.right: info.left
            color: "#0F141B"
            PdcView {
                anchors.centerIn: parent
                width: 262; height: 392
                front: Car.pdcFront; rear: Car.pdcRear; off: Car.pdcOff
                showPath: overlay.trajectory && Car.reverse
            }
        }

        Column {
            id: info
            anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom
            anchors.margins: 16
            width: 238
            spacing: 14

            Text { text: "8 датчика · 4 отпред, 4 отзад"; color: Theme.sub; font.family: Theme.font; font.pixelSize: 15; font.weight: Font.DemiBold }

            Rectangle {
                width: parent.width; height: 74; radius: 12
                color: overlay.allClosest ? Theme.pdcColor(overlay.allClosest.d) : "#123222"
                Column {
                    anchors.left: parent.left; anchors.leftMargin: 14; anchors.verticalCenter: parent.verticalCenter
                    Text {
                        text: overlay.allClosest ? Theme.metres(overlay.allClosest.d) : (Car.pdcOff ? "Изключен" : "Няма препятствия")
                        color: overlay.allClosest ? "#07090D" : Theme.ok
                        font.family: Theme.font; font.pixelSize: overlay.allClosest ? 30 : 18; font.bold: true
                    }
                    Text {
                        visible: !!overlay.allClosest
                        text: overlay.allClosest ? "най-близо · " + overlay.allClosest.side : ""
                        color: "#07090D"; font.family: Theme.font; font.pixelSize: 14; font.weight: Font.DemiBold
                    }
                }
            }

            Repeater {
                model: [{ t: "Отпред, метри (ляво → дясно)", l: Car.pdcFront }, { t: "Отзад, метри (ляво → дясно)", l: Car.pdcRear }]
                Column {
                    required property var modelData
                    spacing: 4
                    Text { text: modelData.t; color: Theme.sub; font.family: Theme.font; font.pixelSize: 13 }
                    Row {
                        spacing: 4
                        Repeater {
                            model: modelData.l
                            Rectangle {
                                required property real modelData
                                width: 56; height: 30; radius: 8; color: Theme.raised
                                Text {
                                    anchors.centerIn: parent
                                    text: modelData < 0 ? "—" : modelData.toFixed(2).replace(".", ",")
                                    color: Theme.pdcColor(modelData); font.family: Theme.font; font.pixelSize: 14; font.weight: Font.DemiBold
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
