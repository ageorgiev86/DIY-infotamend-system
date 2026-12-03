import QtQuick
import Rt3Ui

// The small window that shows a change for ~3 seconds when its own screen is
// not open: volume, climate, ESP, parking sensors... Main.qml decides when.
Item {
    id: layer

    // "bottom" normally; "top", "right" or "topright" where the bottom would hide something.

    property string mode: ""        // "", "simple", "climate", "trip"
    property int trip: 1            // which trip the "trip" window shows
    property string title
    property string value
    property real bar: -1           // 0..1 shows a level bar, -1 hides it
    property string field           // climate field that changed

    function show(t, v, level) {
        title = t; value = v; bar = level === undefined ? -1 : level
        mode = "simple"; hideTimer.restart()
    }
    function showClimate(f) {
        field = f
        mode = "climate"; hideTimer.restart()
    }
    // the stalk button: trip 1, then trip 2, then closed (as on the factory screen)
    function nextTrip() {
        if (mode === "trip" && trip === 2) { mode = ""; return }
        trip = mode === "trip" ? 2 : 1
        mode = "trip"; hideTimer.restart()
    }
    function hide() { mode = "" }

    Timer { id: hideTimer; interval: layer.mode === "trip" ? 8000 : 3000; onTriggered: layer.mode = "" }

    Rectangle {
        id: box
        visible: layer.mode !== ""
        width: content.width + 36
        height: content.height + 24
        radius: 16
        color: Theme.card
        border.color: Theme.accent; border.width: 1
        // always in the middle, between the top and bottom bars
        x: (layer.width - width) / 2
        y: Theme.barHeight + (layer.height - Theme.barHeight - Theme.hintHeight - height) / 2

        Item {
            id: content
            anchors.centerIn: parent
            width: layer.mode === "climate" ? climateRow.width : layer.mode === "trip" ? tripCard.width : simpleCol.width
            height: layer.mode === "climate" ? climateRow.height : layer.mode === "trip" ? tripCard.height : simpleCol.height

            Column {
                id: simpleCol
                visible: layer.mode === "simple"
                spacing: 2
                width: Math.max(250, valueText.implicitWidth, titleText.implicitWidth)
                Text { id: titleText; text: layer.title; color: Theme.sub; font.family: Theme.font; font.pixelSize: 13 }
                Text { id: valueText; text: layer.value; color: Theme.fg; font.family: Theme.font; font.pixelSize: 22; font.bold: true }
                Rectangle {
                    visible: layer.bar >= 0
                    width: parent.width; height: 6; radius: 3; color: Theme.track
                    Rectangle { width: parent.width * Math.max(0, layer.bar); height: 6; radius: 3; color: Theme.accent }
                }
            }

            TripCard {
                id: tripCard
                objectName: "tripPopup"
                visible: layer.mode === "trip"
                n: layer.trip
                width: 330; height: 170
                border.width: 0; glow: false
            }

            ClimateView {
                id: climateRow
                visible: layer.mode === "climate"
                width: 440; height: 170
                compact: true
                bg: Theme.card
                hi: layer.field
            }
        }
    }
}
