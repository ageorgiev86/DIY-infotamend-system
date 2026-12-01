import QtQuick
import Rt3Ui

// Vehicle data in three sections. ◄► / knob / TRIP change the section.
ScreenBase {
    id: screen
    title: "Автомобил"
    hints: [
        { k: "◄►", t: "раздел" },
        { k: "TRIP", t: "следващ раздел" },
        { k: "ESC", t: "назад" },
        { t: "стойностите са примерни, докато свържем шината" }
    ]

    property int tab: 0
    readonly property var v: Car.vehicle
    readonly property var tabNames: ["В момента", "Пътуване", "Обслужване"]

    function nextTab() { tab = (tab + 1) % 3 }

    function cards() {
        if (tab === 0) return [
            { l: "Охладителна течност", v: v.coolant, u: "°C", bar: 0.6, c: Theme.ok },
            { l: "Масло", v: v.oil, u: "°C", bar: 0.64, c: Theme.ok },
            { l: "Акумулатор", v: String(v.battery).replace(".", ","), u: "V", note: "зарежда" },
            { l: "Гориво", v: v.fuelRange, u: "км", bar: v.fuelPercent / 100, c: Theme.accent },
            { l: "Среден разход", v: String(v.consumption).replace(".", ","), u: "л/100" },
            { l: "Обороти", v: v.rpm, u: "об/мин", bar: v.rpm / 7000, c: Theme.accent }
        ]
        if (tab === 1) return [
            { l: "Изминато", v: v.tripKm, u: "км" },
            { l: "Време в движение", v: v.tripTime, u: "ч" },
            { l: "Средна скорост", v: v.avgSpeed, u: "км/ч" },
            { l: "Среден разход", v: String(v.consumption).replace(".", ","), u: "л/100" },
            { l: "Скорост", v: v.speed, u: "км/ч" },
            { l: "ESP", v: v.esp ? "вкл." : "изкл.", u: "" }
        ]
        return [
            { l: "Обслужване след", v: v.serviceKm, u: "км", bar: 0.45, c: Theme.accent },
            { l: "Предни накладки", v: 62, u: "%", bar: 0.62, c: Theme.ok },
            { l: "Акумулатор", v: 88, u: "%", bar: 0.88, c: Theme.ok },
            { l: "Кодове за грешки", v: "Няма", u: "", note: "активни" },
            { l: "Технически преглед", v: "03.2027", u: "" },
            { l: "Налягане в гумите", v: "1 гума", u: "ниско", warn: true }
        ]
    }

    function handleKey(key, isLong) {
        switch (key) {
        case Rt3.Left: case Rt3.RotL: tab = Math.max(0, tab - 1); return true
        case Rt3.Right: case Rt3.RotR: tab = Math.min(2, tab + 1); return true
        default: return false
        }
    }

    Item {
        anchors.fill: parent
        anchors.margins: 14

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
                    Text {
                        id: tabLabel
                        anchors.centerIn: parent
                        text: modelData
                        color: parent.focused ? Theme.fg : Theme.sub
                        font.family: Theme.font; font.pixelSize: 15; font.weight: Font.DemiBold
                    }
                }
            }
        }

        Grid {
            anchors.top: tabs.bottom; anchors.topMargin: 12
            anchors.left: parent.left; anchors.right: tyres.left; anchors.rightMargin: 12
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
                        Text { text: modelData.l; color: Theme.sub; font.family: Theme.font; font.pixelSize: 13 }
                        Row {
                            spacing: 6
                            Text { text: modelData.v; color: modelData.warn ? Theme.warn : Theme.fg; font.family: Theme.font; font.pixelSize: 30; font.bold: true }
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
