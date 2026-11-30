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
        Rectangle {
            id: callPill
            visible: Phone.callState !== "" && Phone.callState !== "incoming"
            anchors.verticalCenter: parent.verticalCenter
            width: callText.implicitWidth + 20; height: 26; radius: 13; color: "#123222"
            Text {
                id: callText
                anchors.centerIn: parent
                color: Theme.ok; font.family: Theme.font; font.pixelSize: 14; font.weight: Font.DemiBold
                function update() {
                    if (Phone.callState === "active" && Phone.callStartMs > 0) {
                        const s = Math.floor((Date.now() - Phone.callStartMs) / 1000)
                        text = "● " + Phone.callName + " · " + Math.floor(s / 60) + ":" + String(s % 60).padStart(2, "0")
                    } else {
                        text = "● " + Phone.callName + (Phone.callState === "held" ? " · задържан" : " · набиране…")
                    }
                }
                Component.onCompleted: update()
                Connections { target: Phone; function onCallChanged() { callText.update() } }
                Timer { interval: 1000; running: callPill.visible; repeat: true; onTriggered: callText.update() }
            }
        }
        Text {
            visible: Phone.connected && Phone.battery >= 0
            text: "☎ " + Phone.battery + " %"
            color: Theme.sub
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
