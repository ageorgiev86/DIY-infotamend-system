import QtQuick
import Rt3Ui

// Rounded panel. When focused it gets the blue frame used for the RT3 focus.
Rectangle {
    property bool focused: false

    radius: 16
    color: focused ? Theme.focusBg : Theme.card
    border.width: focused ? 3 : 1
    border.color: focused ? Theme.accent : Theme.cardLine
}
