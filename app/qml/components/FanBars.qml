import QtQuick
import Rt3Ui

// Seven rising bars for the fan speed.
Row {
    property int level: 0
    property int barHeight: 30

    spacing: 4

    Repeater {
        model: 7
        Rectangle {
            required property int index
            anchors.bottom: parent.bottom
            width: barHeight > 20 ? 8 : 5
            height: Math.round(barHeight * (0.3 + 0.1 * (index + 1)))
            radius: 2
            color: index < level ? Theme.accent : "#2A3442"
        }
    }
}
