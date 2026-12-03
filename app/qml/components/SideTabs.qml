import QtQuick
import Rt3Ui

// Vertical list of sections on the left of a screen, as in the design picture.
// The current one glows. The keys that move between them stay with the screen.
Column {
    id: tabs
    property var names: []
    property int current: 0
    property var icons: []           // optional SVG path per name
    property int itemHeight: 46

    width: 128
    spacing: 8

    Repeater {
        model: tabs.names
        Card {
            required property string modelData
            required property int index
            width: tabs.width; height: tabs.itemHeight; radius: 10
            focused: index === tabs.current
            color: "transparent"
            Row {
                anchors.left: parent.left; anchors.leftMargin: 12
                anchors.verticalCenter: parent.verticalCenter
                spacing: 7
                Icon {
                    visible: !!tabs.icons[index]
                    anchors.verticalCenter: parent.verticalCenter
                    width: 20; height: 20; lineWidth: 2
                    path: tabs.icons[index] || ""
                    color: parent.parent.focused ? Theme.fg : Theme.sub
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData
                    color: parent.parent.focused ? Theme.fg : Theme.sub
                    font.family: Theme.font; font.pixelSize: 16; font.weight: Font.DemiBold
                }
            }
        }
    }
}
