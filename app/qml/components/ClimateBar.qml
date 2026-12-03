import QtQuick
import Rt3Ui

// Bottom bar, as in the design picture: the climate at a glance.
//   driver °C | fan | windscreen | ^ (CLIM opens the climate) | rear window | passenger °C
// It only shows: the climate has its own panel in the car.
Rectangle {
    id: bar
    readonly property var c: Car.climate
    property bool climateOpen: false

    height: Theme.hintHeight
    gradient: Gradient {
        GradientStop { position: 0; color: "#041026" }
        GradientStop { position: 1; color: "#020611" }
    }
    Rectangle { width: parent.width; height: 1; color: Theme.barLine }
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        width: parent.width * 0.7; height: 2
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: "transparent" }
            GradientStop { position: 0.5; color: Theme.accent }
            GradientStop { position: 1; color: "transparent" }
        }
        opacity: 0.7
    }

    function t(v) { return typeof v === "number" ? v.toFixed(1).replace(".", ",") + "°C" : String(v) }

    component Divider: Rectangle { width: 1; height: 28; color: "#1E3F6E"; anchors.verticalCenter: parent.verticalCenter }

    Text {
        objectName: "climLeft"
        anchors.left: parent.left; anchors.leftMargin: 18; anchors.verticalCenter: parent.verticalCenter
        text: bar.t(bar.c.left)
        color: Theme.fg; font.family: Theme.font; font.pixelSize: 24; font.weight: Font.DemiBold
    }
    Text {
        objectName: "climRight"
        anchors.right: parent.right; anchors.rightMargin: 18; anchors.verticalCenter: parent.verticalCenter
        text: bar.t(bar.c.right)
        color: Theme.fg; font.family: Theme.font; font.pixelSize: 24; font.weight: Font.DemiBold
    }

    Row {
        anchors.centerIn: parent
        spacing: 18

        Divider {}
        Row {
            anchors.verticalCenter: parent.verticalCenter
            spacing: 8
            // fan
            Icon {
                anchors.verticalCenter: parent.verticalCenter
                width: 26; height: 26; lineWidth: 2
                path: "M12 12c0-3 1-7 4-7s3 4 0 6zM12 12c3 0 7 1 7 4s-4 3-6 0zM12 12c0 3-1 7-4 7s-3-4 0-6zM12 12c-3 0-7-1-7-4s4-3 6 0z"
                color: bar.c.fan > 0 || bar.c.auto ? Theme.fg : Theme.muted
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: bar.c.auto ? "AUTO" : bar.c.fan > 0 ? String(bar.c.fan) : "OFF"
                color: bar.c.auto ? Theme.accent : Theme.fg
                font.family: Theme.font; font.pixelSize: 15; font.weight: Font.DemiBold
            }
        }
        Divider {}
        // windscreen demist
        Icon {
            anchors.verticalCenter: parent.verticalCenter
            width: 28; height: 28; lineWidth: 2
            path: "M3 8q9-6 18 0l-2 9H5zM9 16q-1-2 0-4t0-4M12 16q-1-2 0-4t0-4M15 16q-1-2 0-4t0-4"
            color: bar.c.frontDefrost ? "#FF9F43" : Theme.fg
        }
        // CLIM: opens the climate picture
        Item {
            anchors.verticalCenter: parent.verticalCenter
            width: 64; height: 40
            Rectangle {
                anchors.fill: parent; radius: 12
                color: bar.climateOpen ? Theme.focusBg : "transparent"
                border.width: bar.climateOpen ? 1 : 0; border.color: Theme.accent
            }
            Icon {
                anchors.centerIn: parent
                width: 30; height: 30; lineWidth: 2.6
                path: "M5 15l7-7 7 7"
                color: Theme.fg
            }
        }
        // rear window heating
        Icon {
            anchors.verticalCenter: parent.verticalCenter
            width: 28; height: 28; lineWidth: 2
            path: "M4 6h16v12H4zM8 15q-1-2 0-3.5t0-3.5M12 15q-1-2 0-3.5t0-3.5M16 15q-1-2 0-3.5t0-3.5"
            color: bar.c.rearDefrost ? "#FF9F43" : Theme.fg
        }
        Divider {}
    }
}
