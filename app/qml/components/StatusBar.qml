import QtQuick
import Rt3Ui

// Top bar, as in the design picture:
//   home (lit on the home screen) | clock, outside temperature | logo | state icons | date.
// The logo is the brand picture (--logo, or the one made from the start-up picture);
// without one the screen's title takes its place.
Rectangle {
    id: bar
    property string title
    property bool muted: false
    property bool mediaOff: false
    property bool home: false
    property url logo: ""

    height: Theme.barHeight
    gradient: Gradient {
        GradientStop { position: 0; color: "#06101F" }
        GradientStop { position: 1; color: "#030712" }
    }

    // glowing line along the bottom
    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.barLine }
    Rectangle {
        anchors.bottom: parent.bottom; anchors.horizontalCenter: parent.horizontalCenter
        width: parent.width * 0.6; height: 2
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: "transparent" }
            GradientStop { position: 0.5; color: Theme.accent }
            GradientStop { position: 1; color: "transparent" }
        }
        opacity: 0.8
    }

    component Divider: Rectangle { width: 1; height: 26; color: "#1E3F6E"; anchors.verticalCenter: parent.verticalCenter }

    Row {
        anchors.left: parent.left; anchors.leftMargin: 14
        anchors.verticalCenter: parent.verticalCenter
        spacing: 12

        Icon {
            anchors.verticalCenter: parent.verticalCenter
            width: 26; height: 26; lineWidth: 2.2
            path: "M3 11 12 3l9 8M5 9.5V21h5v-6h4v6h5V9.5"
            color: bar.home ? Theme.accent : Theme.fg
        }
        Divider {}
        Text {
            id: clock
            anchors.verticalCenter: parent.verticalCenter
            color: Theme.fg; font.family: Theme.font; font.pixelSize: 22; font.weight: Font.DemiBold
            function update() { text = Qt.formatTime(new Date(), "H:mm") }
            Component.onCompleted: update()
            Timer { interval: 1000; running: true; repeat: true; onTriggered: clock.update() }
        }
        Column {
            anchors.verticalCenter: parent.verticalCenter
            Text { text: Car.vehicle.outside + "°C"; color: Theme.fg; font.family: Theme.font; font.pixelSize: 15; font.weight: Font.DemiBold }
            Text { text: "Външна"; color: Theme.sub; font.family: Theme.font; font.pixelSize: 10 }
        }
    }

    // logo in the middle, or the title
    Image {
        anchors.centerIn: parent
        visible: bar.logo.toString() !== "" && status === Image.Ready
        source: bar.logo
        height: Theme.barHeight - 10
        width: Math.min(160, implicitWidth * height / Math.max(1, implicitHeight))
        fillMode: Image.PreserveAspectFit
        smooth: true; mipmap: true
    }
    Text {
        anchors.centerIn: parent
        visible: bar.logo.toString() === ""
        text: bar.title
        color: Theme.fg; font.family: Theme.font; font.pixelSize: 18; font.weight: Font.DemiBold
    }

    Row {
        anchors.right: parent.right; anchors.rightMargin: 14
        anchors.verticalCenter: parent.verticalCenter
        spacing: 12

        Text {
            visible: bar.mediaOff
            text: "медия изкл."
            color: Theme.sub; font.family: Theme.font; font.pixelSize: 14
            anchors.verticalCenter: parent.verticalCenter
        }
        Text {
            visible: bar.muted
            text: "без звук"
            color: Theme.warn; font.family: Theme.font; font.pixelSize: 14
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
        // the phone's battery, once it is connected and reports it
        Row {
            visible: Phone.connected && Phone.battery >= 0
            anchors.verticalCenter: parent.verticalCenter
            spacing: 4
            Item {
                anchors.verticalCenter: parent.verticalCenter
                width: 22; height: 11
                Rectangle {
                    width: 19; height: 11; radius: 3
                    color: "transparent"; border.width: 1.5; border.color: Theme.sub
                    Rectangle {
                        x: 2.5; y: 2.5; height: parent.height - 5; radius: 1
                        width: Math.max(1.5, (parent.width - 5) * Math.min(100, Phone.battery) / 100)
                        color: Phone.battery <= 15 ? Theme.bad : Theme.sub
                    }
                }
                Rectangle { x: 19.5; y: 3.5; width: 2; height: 4; radius: 1; color: Theme.sub }
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: Phone.battery + "%"
                color: Phone.battery <= 15 ? Theme.bad : Theme.sub
                font.family: Theme.font; font.pixelSize: 13
            }
        }
        // Wi-Fi: lit while a phone is on the system's network for Android Auto
        Icon {
            objectName: "wifiIcon"
            visible: AndroidAuto.enabled
            anchors.verticalCenter: parent.verticalCenter
            width: 20; height: 20; lineWidth: 2.2
            path: "M2 9Q12 0 22 9M5 12.5Q12 6 19 12.5M8.5 16Q12 13 15.5 16M12 20h.01"
            color: AndroidAuto.state === "connected" || AndroidAuto.state === "projecting" ? Theme.fg : "#2E4466"
        }
        // Bluetooth: lit while the phone is connected
        Icon {
            objectName: "btIcon"
            anchors.verticalCenter: parent.verticalCenter
            width: 20; height: 20; lineWidth: 2.2
            path: "m7 7 10 10-5 5V2l5 5L7 17"
            color: Phone.connected ? Theme.fg : "#2E4466"
        }
        Divider {}
        Text {
            id: date
            anchors.verticalCenter: parent.verticalCenter
            color: Theme.fg; font.family: Theme.font; font.pixelSize: 15
            readonly property var days: ["Нд", "Пн", "Вт", "Ср", "Чт", "Пт", "Сб"]
            function update() { const d = new Date(); text = days[d.getDay()] + ", " + Qt.formatDate(d, "dd.MM.yyyy") }
            Component.onCompleted: update()
            Timer { interval: 60000; running: true; repeat: true; onTriggered: date.update() }
        }
    }
}
