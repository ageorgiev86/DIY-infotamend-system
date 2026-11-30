import QtQuick
import Rt3Ui

// Incoming call over every screen (also over the camera): green answers,
// red declines. Main.qml routes the keys.
Rectangle {
    visible: Phone.callState === "incoming"
    color: "#F20B0E13"

    Column {
        anchors.centerIn: parent
        spacing: 14
        Text { anchors.horizontalCenter: parent.horizontalCenter; text: "Входящо обаждане"; color: Theme.sub; font.family: Theme.font; font.pixelSize: 16 }
        Text { anchors.horizontalCenter: parent.horizontalCenter; text: Phone.callName; color: Theme.fg; font.family: Theme.font; font.pixelSize: 40; font.bold: true }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: Phone.callNumber !== "" && Phone.callNumber !== Phone.callName
            text: Phone.callNumber; color: Theme.sub; font.family: Theme.font; font.pixelSize: 18
        }
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 24
            topPadding: 10
            Row { spacing: 8; Kb { text: "Зелен"; textColor: Theme.ok } Text { text: "приеми"; color: Theme.sub; font.family: Theme.font; font.pixelSize: 16; anchors.verticalCenter: parent.verticalCenter } }
            Row { spacing: 8; Kb { text: "Червен"; textColor: Theme.bad } Text { text: "откажи"; color: Theme.sub; font.family: Theme.font; font.pixelSize: 16; anchors.verticalCenter: parent.verticalCenter } }
        }
    }
}
