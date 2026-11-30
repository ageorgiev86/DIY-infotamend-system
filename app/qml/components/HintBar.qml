import QtQuick
import Rt3Ui

// Bottom bar that tells which RT3 keys work on the current screen.
// hints: [{ k: "OK", t: "отвори" }, { t: "plain text" }]
Rectangle {
    property var hints: []

    height: Theme.hintHeight
    color: Theme.bar
    clip: true

    Rectangle { anchors.top: parent.top; width: parent.width; height: 1; color: Theme.barLine }

    Row {
        anchors.left: parent.left
        anchors.leftMargin: 18
        anchors.verticalCenter: parent.verticalCenter
        spacing: 18

        Repeater {
            model: hints
            Row {
                required property var modelData
                spacing: 6
                Kb {
                    visible: !!modelData.k
                    text: modelData.k || ""
                    anchors.verticalCenter: parent.verticalCenter
                }
                Text {
                    text: modelData.t || ""
                    color: Theme.sub
                    font.family: Theme.font
                    font.pixelSize: 13
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
        }
    }
}
