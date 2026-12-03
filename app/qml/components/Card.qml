import QtQuick
import Rt3Ui

// Rounded panel, a soft navy gradient. When focused it lights up: brighter blue
// with a glowing frame, the RT3 focus.
Rectangle {
    id: card
    property bool focused: false
    property bool glow: focused          // the halo round the frame

    radius: 14
    gradient: Gradient {
        GradientStop { position: 0; color: card.focused ? Theme.focusTop : Theme.cardTop }
        GradientStop { position: 1; color: card.focused ? Theme.focusBg : Theme.card }
    }
    border.width: focused ? 2 : 1
    border.color: focused ? "#7CC4FF" : Theme.cardLine

    // halo: rings of fading blue behind the card (no shader, cheap on the Pi)
    Repeater {
        model: card.glow ? 3 : 0
        Rectangle {
            required property int index
            z: -1
            anchors.fill: parent
            anchors.margins: -(index + 1) * 2
            radius: card.radius + (index + 1) * 2
            color: "transparent"
            border.width: 2
            border.color: Theme.glow
            opacity: 0.45 - index * 0.13
        }
    }
}
