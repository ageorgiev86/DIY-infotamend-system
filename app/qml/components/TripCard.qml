import QtQuick
import Rt3Ui

// One trip of the trip computer: average consumption, distance, average speed
// and time. Used on the Vehicle screen and in the pop-up of the stalk button.
Card {
    id: card
    property int n: 1
    readonly property var t: Car.vehicle["trip" + n] || ({})

    function dec(x) { return x < 0 ? "–" : x.toFixed(1).replace(".", ",") }

    Column {
        x: 16; y: 12
        width: parent.width - 32
        spacing: 10
        Row {
            spacing: 8
            Icon {
                anchors.verticalCenter: parent.verticalCenter
                width: 20; height: 20; lineWidth: 2; color: Theme.accent
                path: "M4 19h16M6 19V9l6-5 6 5v10M10 19v-5h4v5"
            }
            Text { text: "Пътуване " + card.n; color: Theme.fg; font.family: Theme.font; font.pixelSize: 17; font.weight: Font.DemiBold }
        }
        Column {
            Text { text: "Среден разход"; color: Theme.sub; font.family: Theme.font; font.pixelSize: 12 }
            Row {
                spacing: 6
                Text { id: cons; text: card.dec(card.t.consumption); color: Theme.fg; font.family: Theme.font; font.pixelSize: 34; font.bold: true }
                Text { anchors.baseline: cons.baseline; text: "л/100 км"; color: Theme.sub; font.family: Theme.font; font.pixelSize: 14 }
            }
        }
        Grid {
            columns: card.width >= 300 ? 3 : 1
            columnSpacing: 18; rowSpacing: 8
            Repeater {
                model: [
                    { l: "Изминато", v: card.t.km, u: "км" },
                    { l: "Ср. скорост", v: card.t.avgSpeed < 0 ? "–" : card.t.avgSpeed, u: "км/ч" },
                    { l: "Време", v: card.t.time, u: "ч" }
                ]
                Column {
                    required property var modelData
                    Text { text: modelData.l; color: Theme.sub; font.family: Theme.font; font.pixelSize: 12 }
                    Row {
                        spacing: 4
                        Text { id: val; text: modelData.v === undefined ? "–" : modelData.v; color: Theme.fg; font.family: Theme.font; font.pixelSize: 18; font.weight: Font.DemiBold }
                        Text { anchors.baseline: val.baseline; text: modelData.u; color: Theme.sub; font.family: Theme.font; font.pixelSize: 12 }
                    }
                }
            }
        }
    }
}
