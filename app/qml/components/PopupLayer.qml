import QtQuick
import Rt3Ui

// The small window that shows a change for ~3 seconds when its own screen is
// not open: volume, climate, ESP, parking sensors... Main.qml decides when.
Item {
    id: layer

    // "bottom" normally; "top", "right" or "topright" where the bottom would hide something.
    property string placement: "bottom"

    property string mode: ""        // "", "simple", "climate"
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
    function hide() { mode = "" }

    Timer { id: hideTimer; interval: 3000; onTriggered: layer.mode = "" }

    Rectangle {
        id: box
        visible: layer.mode !== ""
        width: content.width + 36
        height: content.height + 24
        radius: 16
        color: "#141922"
        border.color: "#2F3A49"
        x: layer.placement === "right" || layer.placement === "topright" ? layer.width - width - 14 : (layer.width - width) / 2
        y: layer.placement === "top" ? Theme.barHeight + 66
         : layer.placement === "topright" ? Theme.barHeight + 14
         : layer.height - Theme.hintHeight - 14 - height

        Item {
            id: content
            anchors.centerIn: parent
            width: layer.mode === "climate" ? climateRow.width : simpleCol.width
            height: layer.mode === "climate" ? climateRow.height : simpleCol.height

            Column {
                id: simpleCol
                visible: layer.mode === "simple"
                spacing: 2
                width: Math.max(250, valueText.implicitWidth, titleText.implicitWidth)
                Text { id: titleText; text: layer.title; color: Theme.sub; font.family: Theme.font; font.pixelSize: 13 }
                Text { id: valueText; text: layer.value; color: Theme.fg; font.family: Theme.font; font.pixelSize: 22; font.bold: true }
                Rectangle {
                    visible: layer.bar >= 0
                    width: parent.width; height: 6; radius: 3; color: "#2A3442"
                    Rectangle { width: parent.width * Math.max(0, layer.bar); height: 6; radius: 3; color: Theme.accent }
                }
            }

            ClimateView {
                id: climateRow
                visible: layer.mode === "climate"
                width: 440; height: 170
                compact: true
                bg: "#141922"
                hi: layer.field
            }
        }
    }
}
