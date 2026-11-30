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
        color: "#F7141922"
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

            Row {
                id: climateRow
                visible: layer.mode === "climate"
                spacing: 10
                readonly property var c: Car.climate

                Repeater {
                    model: [
                        { label: "Шофьор", t: climateRow.c.left, d: climateRow.c.distLeft, on: layer.field === "l" || layer.field === "dl" },
                        { label: "fan" },
                        { label: "Пътник", t: climateRow.c.right, d: climateRow.c.distRight, on: layer.field === "r" || layer.field === "dr" }
                    ]
                    Rectangle {
                        required property var modelData
                        width: 104; height: 70; radius: 10
                        color: (modelData.on || (modelData.label === "fan" && layer.field === "fan")) ? Theme.focusBg : "transparent"
                        border.width: color === Theme.focusBg ? 2 : 0
                        border.color: Theme.accent
                        Column {
                            anchors.centerIn: parent
                            spacing: 2
                            visible: modelData.label !== "fan"
                            Text { anchors.horizontalCenter: parent.horizontalCenter; text: modelData.label || ""; color: Theme.sub; font.family: Theme.font; font.pixelSize: 13 }
                            Text { anchors.horizontalCenter: parent.horizontalCenter; text: modelData.t !== undefined ? Theme.temp(modelData.t) : ""; color: Theme.fg; font.family: Theme.font; font.pixelSize: 21; font.bold: true }
                            Text { anchors.horizontalCenter: parent.horizontalCenter; text: modelData.d || ""; color: Theme.sub; font.family: Theme.font; font.pixelSize: 12 }
                        }
                        Column {
                            anchors.centerIn: parent
                            spacing: 6
                            visible: modelData.label === "fan"
                            FanBars { anchors.horizontalCenter: parent.horizontalCenter; level: climateRow.c.fan; barHeight: 18 }
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: climateRow.c.auto ? "AUTO" : (climateRow.c.fan ? "степен " + climateRow.c.fan : "изкл.")
                                color: Theme.sub; font.family: Theme.font; font.pixelSize: 13
                            }
                        }
                    }
                }

                // Extra chip for switches that have no place in the three zones.
                Rectangle {
                    readonly property var extra: ({
                        front: ["Предно стъкло", climateRow.c.frontDefrost ? "вкл." : "изкл."],
                        rear: ["Задно стъкло", climateRow.c.rearDefrost ? "вкл." : "изкл."],
                        recirc: ["Въздух", climateRow.c.recirc ? "рециркулация" : "външен"],
                        auto: ["Режим", "AUTO"]
                    })[layer.field]
                    visible: !!extra
                    width: Math.max(104, extraValue.implicitWidth + 20); height: 70; radius: 10
                    color: Theme.focusBg; border.width: 2; border.color: Theme.accent
                    Column {
                        anchors.centerIn: parent
                        spacing: 2
                        Text { anchors.horizontalCenter: parent.horizontalCenter; text: parent.parent.extra ? parent.parent.extra[0] : ""; color: Theme.sub; font.family: Theme.font; font.pixelSize: 13 }
                        Text { id: extraValue; anchors.horizontalCenter: parent.horizontalCenter; text: parent.parent.extra ? parent.parent.extra[1] : ""; color: Theme.fg; font.family: Theme.font; font.pixelSize: 18; font.bold: true }
                    }
                }
            }
        }
    }
}
