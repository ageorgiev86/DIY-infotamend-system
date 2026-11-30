import QtQuick
import Rt3Ui
import "../images/pdc/pieces.js" as Pdc

// 8-zone parking sensor view made from the parking sensor picture
// (mockup/source/parktronic.jpg), cut into the car and its arc pieces by
// app/tools/pdc_slices.py. 4 sensors in front and 4 behind, each with red
// (near), orange and green (far) pieces. The pieces light from the outside in
// up to the obstacle's distance; the rest stay dim.
Item {
    id: view
    property var front: [-1, -1, -1, -1]
    property var rear: [-1, -1, -1, -1]
    property bool off: false
    property bool showPath: false

    readonly property var pdc: Pdc.data
    readonly property real s: Math.min(width / pdc.size[0], height / pdc.size[1])

    // 0 red, 1 orange, 2 green: the closest band the obstacle is in; 3 = nothing
    function hitLevel(d, sensor) {
        if (d < 0) return 3
        const range = (sensor === 0 || sensor === 3) ? 0.9 : 1.5
        return Math.max(0, Math.min(2, Math.floor(d / range * 3)))
    }

    Item {
        id: art
        width: view.pdc.size[0]; height: view.pdc.size[1]
        anchors.centerIn: parent
        scale: view.s

        // the way back, behind the car
        Rectangle {
            visible: view.showPath
            x: view.pdc.car.x + view.pdc.car.w * 0.18
            y: view.pdc.car.y + view.pdc.car.h - 8
            width: view.pdc.car.w * 0.64
            height: art.height - y
            gradient: Gradient {
                GradientStop { position: 0; color: "#80FF9F43" }
                GradientStop { position: 1; color: "#00FF9F43" }
            }
        }

        Image {
            visible: view.off
            source: "../images/pdc/off.png"
            smooth: true; mipmap: true
        }

        Repeater {
            model: view.off ? [] : view.pdc.pieces
            Image {
                required property var modelData
                x: modelData.x; y: modelData.y
                source: "../images/pdc/" + modelData.file
                smooth: true; mipmap: true
                readonly property real dist: (modelData.end === "f" ? view.front : view.rear)[modelData.sensor]
                opacity: modelData.level >= view.hitLevel(dist, modelData.sensor) ? 1 : 0.16
            }
        }

        Image {
            x: view.pdc.car.x; y: view.pdc.car.y
            source: "../images/pdc/" + view.pdc.car.file
            smooth: true; mipmap: true
        }
    }
}
