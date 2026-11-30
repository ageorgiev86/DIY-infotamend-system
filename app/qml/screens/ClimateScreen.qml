import QtQuick
import Rt3Ui

// Dual-zone climate, display only: the car's own climate panel sets it.
// A value that just changed gets a blue frame for a moment (flash()).
ScreenBase {
    id: screen
    title: "Климатик"
    hints: [
        { t: "Настройва се от панела на климатика" },
        { t: "на другите екрани промяната излиза в малък прозорец" },
        { k: "ESC", t: "назад" }
    ]

    readonly property var c: Car.climate
    property string hi: ""

    function flash(field) { hi = field; hiTimer.restart() }
    Timer { id: hiTimer; interval: 1500; onTriggered: screen.hi = "" }

    ClimateView {
        anchors.fill: parent
        anchors.margins: 10
        climate: screen.c
        hi: screen.hi
    }
}
