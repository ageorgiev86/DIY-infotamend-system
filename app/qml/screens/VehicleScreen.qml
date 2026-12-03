import QtQuick
import Rt3Ui

// Vehicle data in three sections, as tabs on the left.
// ▲▼ / knob / TRIP change the section. Trip section: ◄► trip 1 / 2, hold C resets it.
ScreenBase {
    id: screen
    title: "Автомобил"
    hints: tab === 1
        ? [{ k: "▲▼", t: "раздел" }, { k: "◄►", t: "пътуване 1 / 2" }, { k: "C", t: "задръж: нулирай" }, { k: "ESC", t: "назад" }]
        : [{ k: "▲▼", t: "раздел" }, { k: "TRIP", t: "следващ раздел" }, { k: "ESC", t: "назад" }, { t: "стойностите са примерни, докато свържем шината" }]

    property int tab: 0
    property int trip: 1
    readonly property var v: Car.vehicle
    readonly property var tabNames: ["В момента", "Пътуване", "Обслужване"]

    function nextTab() { tab = (tab + 1) % 3 }

    function cards() {
        if (tab === 0) return [
            { l: "Охл. течност", v: v.coolant, u: "°C", bar: 0.6, c: Theme.ok },
            { l: "Масло", v: v.oil, u: "°C", bar: 0.64, c: Theme.ok },
            { l: "Акумулатор", v: String(v.battery).replace(".", ","), u: "V", note: "зарежда" },
            { l: "Гориво", v: v.fuelRange, u: "км", bar: v.fuelPercent / 100, c: Theme.accent },
            { l: "Разход сега", v: v.instant < 0 ? "–" : v.instant.toFixed(1).replace(".", ","), u: "л/100", bar: v.instant < 0 ? 0 : v.instant / 20, c: Theme.accent },
            { l: "Обороти", v: v.rpm, u: "об/м", bar: v.rpm / 7000, c: Theme.accent }
        ]
        if (tab === 1) return []
        return [
            { l: "До обслужване", v: v.serviceKm, u: "км", bar: 0.45, c: Theme.accent },
            { l: "Накладки", v: 62, u: "%", bar: 0.62, c: Theme.ok },
            { l: "Акумулатор", v: 88, u: "%", bar: 0.88, c: Theme.ok },
            { l: "Грешки", v: "Няма", u: "", note: "активни" },
            { l: "Тех. преглед", v: "03.2027", u: "" },
            { l: "Гуми", v: "1 ниска", u: "", warn: true }
        ]
    }

    function handleKey(key, isLong) {
        switch (key) {
        case Rt3.Up: case Rt3.RotL: tab = Math.max(0, tab - 1); return true
        case Rt3.Down: case Rt3.RotR: tab = Math.min(2, tab + 1); return true
        case Rt3.Left: if (tab === 1) { trip = 1; return true } return false
        case Rt3.Right: if (tab === 1) { trip = 2; return true } return false
        case Rt3.C: if (tab === 1 && isLong) { Car.resetTrip(trip); return true } return tab === 1
        default: return false
        }
    }

    Item {
        anchors.fill: parent
        anchors.margins: 14

        SideTabs {
            id: tabs
            width: 146
            names: screen.tabNames
            current: screen.tab
            itemHeight: 52
            icons: [
                "M12 13a8 8 0 1 0 0.01 0M12 13l4-4M4 13h2M18 13h2M12 5v2",
                "M4 19h16M6 19V9l6-5 6 5v10M10 19v-5h4v5",
                "M14.7 6.3a4 4 0 0 0-5.4 5.4L3 18l3 3 6.3-6.3a4 4 0 0 0 5.4-5.4l-2.5 2.5-2.4-.6-.6-2.4z"
            ]
        }

        Row {
            visible: screen.tab === 1
            anchors.left: tabs.right; anchors.leftMargin: 12
            anchors.right: tyres.left; anchors.rightMargin: 12
            anchors.top: parent.top; anchors.bottom: parent.bottom
            spacing: 10
            Repeater {
                model: [1, 2]
                TripCard {
                    required property int modelData
                    n: modelData
                    focused: screen.trip === modelData
                    width: (parent.width - 10) / 2; height: parent.height
                }
            }
        }

        Grid {
            visible: screen.tab !== 1
            anchors.top: parent.top
            anchors.left: tabs.right; anchors.leftMargin: 12; anchors.right: tyres.left; anchors.rightMargin: 12
            anchors.bottom: parent.bottom
            columns: 3
            spacing: 10

            Repeater {
                model: screen.cards()
                Card {
                    required property var modelData
                    width: (parent.width - 20) / 3
                    height: (parent.height - 10) / 2
                    radius: 14
                    Column {
                        anchors.left: parent.left; anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.margins: 14
                        spacing: 6
                        Text { width: parent.width; elide: Text.ElideRight; text: modelData.l; color: Theme.sub; font.family: Theme.font; font.pixelSize: 12 }
                        Row {
                            spacing: 6
                            Text { text: modelData.v; color: modelData.warn ? Theme.warn : Theme.fg; font.family: Theme.font; font.pixelSize: 26; font.bold: true }
                            Text { text: modelData.u; color: Theme.sub; font.family: Theme.font; font.pixelSize: 15; anchors.baseline: parent.children[0].baseline }
                        }
                        Rectangle {
                            visible: modelData.bar !== undefined
                            width: parent.width; height: 5; radius: 3; color: Theme.track
                            Rectangle { width: parent.width * Math.min(1, modelData.bar || 0); height: 5; radius: 3; color: modelData.c || Theme.accent }
                        }
                        Text {
                            visible: !!modelData.note
                            text: modelData.note || ""
                            color: modelData.note === "зарежда" ? Theme.ok : Theme.sub
                            font.family: Theme.font; font.pixelSize: 13
                        }
                    }
                }
            }
        }

        Card {
            id: tyres
            anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom
            width: 196
            Text {
                anchors.horizontalCenter: parent.horizontalCenter; y: 12
                text: "Гуми, bar"; color: Theme.sub; font.family: Theme.font; font.pixelSize: 14; font.weight: Font.DemiBold
            }
            // the car from above (the same photo as the parking sensors) with the four pressures
            Image {
                id: carTop
                anchors.horizontalCenter: parent.horizontalCenter
                height: Math.min(parent.height - 70, 300)
                y: 40 + (parent.height - 40 - height) / 2
                width: height * 300 / 665
                source: "../images/pdc-car.png"
                smooth: true; mipmap: true
                // where the wheels are on the picture (300 x 665, front up)
                readonly property real k: height / 665
                readonly property var wheels: [
                    { x: 23, y: 140, i: 0 }, { x: 278, y: 140, i: 1 },
                    { x: 23, y: 512, i: 2 }, { x: 278, y: 512, i: 3 }
                ]
            }
            Repeater {
                model: carTop.wheels
                Item {
                    required property var modelData
                    readonly property real p: screen.v.tyres[modelData.i]
                    readonly property bool low: p < 2.2
                    readonly property bool leftSide: modelData.i % 2 === 0
                    readonly property real cx: carTop.x + modelData.x * carTop.k
                    readonly property real cy: carTop.y + modelData.y * carTop.k
                    // the tyre: orange when the pressure is low
                    Rectangle {
                        x: parent.cx - width / 2; y: parent.cy - height / 2
                        width: 7; height: 30; radius: 3
                        color: parent.low ? "#FF9F43" : "#4A5463"
                    }
                    Text {
                        x: parent.leftSide ? parent.cx - implicitWidth - 8 : parent.cx + 8
                        y: parent.cy - implicitHeight / 2
                        text: String(parent.p).replace(".", ",")
                        color: parent.low ? Theme.warn : Theme.fg
                        font.family: Theme.font; font.pixelSize: 18; font.bold: true
                    }
                }
            }
        }
    }
}
