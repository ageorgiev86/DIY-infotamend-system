import QtQuick
import Rt3Ui

// Dual-zone climate, display only: the car's own climate panel sets it.
// A value that just changed gets a blue frame for a moment (flash()).
ScreenBase {
    id: screen
    title: "Климатик"
    hints: [
        { t: "Настройва се от панела на климатика" },
        { t: "на другите екрани промяната излиза в малък прозорец" },
        { k: "ESC", t: "назад" }
    ]

    readonly property var c: Car.climate
    property string hi: ""

    function flash(field) { hi = field; hiTimer.restart() }
    Timer { id: hiTimer; interval: 1500; onTriggered: screen.hi = "" }

    component Zone: Card {
        property string label
        property real temp
        property string dist
        property bool tempHi
        property bool distHi
        focused: tempHi
        Column {
            anchors.centerIn: parent
            spacing: 10
            Text { anchors.horizontalCenter: parent.horizontalCenter; text: label; color: Theme.sub; font.family: Theme.font; font.pixelSize: 15 }
            Text { anchors.horizontalCenter: parent.horizontalCenter; text: Theme.temp(temp); color: Theme.fg; font.family: Theme.font; font.pixelSize: 54; font.bold: true }
            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                width: distText.implicitWidth + 20; height: 30; radius: 10
                color: "transparent"; border.width: distHi ? 2 : 0; border.color: Theme.accent
                Text { id: distText; anchors.centerIn: parent; text: dist; color: "#C5CDD8"; font.family: Theme.font; font.pixelSize: 15; font.weight: Font.DemiBold }
            }
        }
    }

    component Chip: Rectangle {
        property string text
        property bool on
        property bool flashOn
        width: chipText.implicitWidth + 20; height: 32; radius: 9
        color: on ? Theme.focusBg : Theme.raised
        border.width: flashOn ? 2 : 0; border.color: Theme.accent
        Text { id: chipText; anchors.centerIn: parent; text: parent.text; color: parent.on ? Theme.accent : Theme.muted; font.family: Theme.font; font.pixelSize: 14; font.weight: Font.DemiBold }
    }

    Row {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 12

        Zone {
            width: (parent.width - 250 - 24) / 2; height: parent.height
            label: "Шофьор"; temp: screen.c.left; dist: screen.c.distLeft
            tempHi: screen.hi === "l"; distHi: screen.hi === "dl"
        }

        Card {
            width: 250; height: parent.height
            Column {
                anchors.fill: parent; anchors.margins: 16
                spacing: 12
                Rectangle {
                    width: parent.width; height: 44; radius: 10
                    color: "transparent"; border.width: screen.hi === "fan" || screen.hi === "auto" ? 2 : 0; border.color: Theme.accent
                    Text {
                        anchors.left: parent.left; anchors.leftMargin: 6; anchors.verticalCenter: parent.verticalCenter
                        text: screen.c.auto ? "AUTO" : "Ръчно"
                        color: screen.c.auto ? Theme.accent : Theme.fg
                        font.family: Theme.font; font.pixelSize: 24; font.bold: true
                    }
                    FanBars { anchors.right: parent.right; anchors.rightMargin: 6; anchors.verticalCenter: parent.verticalCenter; level: screen.c.fan; barHeight: 30 }
                }
                Text {
                    text: "Вентилатор: " + (screen.c.fan ? "степен " + screen.c.fan + " от 7" : "изключен")
                    color: Theme.sub; font.family: Theme.font; font.pixelSize: 13
                }
                Flow {
                    width: parent.width; spacing: 6
                    Chip { text: "Предно стъкло"; on: screen.c.frontDefrost; flashOn: screen.hi === "front" }
                    Chip { text: "Задно стъкло"; on: screen.c.rearDefrost; flashOn: screen.hi === "rear" }
                    Chip { text: screen.c.recirc ? "Рециркулация" : "Външен въздух"; on: screen.c.recirc; flashOn: screen.hi === "recirc" }
                }
            }
        }

        Zone {
            width: (parent.width - 250 - 24) / 2; height: parent.height
            label: "Пътник"; temp: screen.c.right; dist: screen.c.distRight
            tempHi: screen.hi === "r"; distHi: screen.hi === "dr"
        }
    }
}
