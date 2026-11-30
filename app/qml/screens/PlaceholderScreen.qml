import QtQuick
import Rt3Ui

// Screens that are planned but not built yet. They still take part in the
// navigation, so the RT3 keys already lead to them.
ScreenBase {
    id: screen
    property string message
    property string stage

    hints: [{ k: "MENU", t: "начало" }, { k: "ESC", t: "назад" }]

    Card {
        anchors.fill: parent
        anchors.margins: 14
        Column {
            anchors.centerIn: parent
            spacing: 10
            Text { anchors.horizontalCenter: parent.horizontalCenter; text: screen.title; color: Theme.fg; font.family: Theme.font; font.pixelSize: 30; font.bold: true }
            Text { anchors.horizontalCenter: parent.horizontalCenter; text: screen.message; color: Theme.sub; font.family: Theme.font; font.pixelSize: 17 }
            Text { anchors.horizontalCenter: parent.horizontalCenter; text: screen.stage; color: Theme.accent; font.family: Theme.font; font.pixelSize: 15 }
        }
    }
}
