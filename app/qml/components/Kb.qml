import QtQuick
import Rt3Ui

// A key badge such as [OK] or [ESC] used in hints.
Rectangle {
    property alias text: label.text
    property color textColor: Theme.fg

    implicitWidth: Math.max(24, label.implicitWidth + 12)
    implicitHeight: 22
    radius: 5
    color: "#1F2630"

    Text {
        id: label
        anchors.centerIn: parent
        color: parent.textColor
        font.family: Theme.font
        font.pixelSize: 12
        font.bold: true
    }
}
