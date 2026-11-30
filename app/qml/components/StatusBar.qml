import QtQuick
import Rt3Ui

// Top bar: screen title, outside temperature, volume state, clock.
Rectangle {
    id: bar
    property string title
    property bool muted: false

    height: Theme.barHeight
    color: Theme.bar

    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.barLine }

    Text {
        anchors.left: parent.left
        anchors.leftMargin: 18
        anchors.verticalCenter: parent.verticalCenter
        text: bar.title
        color: Theme.fg
        font.family: Theme.font
        font.pixelSize: 18
        font.weight: Font.DemiBold
    }

    Row {
        anchors.right: parent.right
        anchors.rightMargin: 18
        anchors.verticalCenter: parent.verticalCenter
        spacing: 14

        Text {
            visible: bar.muted
            text: "без звук"
            color: Theme.warn
            font.family: Theme.font
            font.pixelSize: 15
            anchors.verticalCenter: parent.verticalCenter
        }
        Text {
            text: Car.vehicle.outside + " °C"
            color: Theme.sub
            font.family: Theme.font
            font.pixelSize: 15
            anchors.verticalCenter: parent.verticalCenter
        }
        Text {
            id: clock
            color: Theme.fg
            font.family: Theme.font
            font.pixelSize: 18
            font.weight: Font.DemiBold
            anchors.verticalCenter: parent.verticalCenter
            function update() { text = Qt.formatTime(new Date(), "H:mm") }
            Component.onCompleted: update()
            Timer { interval: 1000; running: true; repeat: true; onTriggered: clock.update() }
        }
    }
}
