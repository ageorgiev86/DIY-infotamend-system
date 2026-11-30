import QtQuick
import Rt3Ui

// Line icon drawn from an SVG path in a 24 x 24 box (same icons as the mockup).
// Canvas keeps it working with every Qt Quick backend, without extra modules.
Canvas {
    id: icon
    property string path
    property color color: Theme.fg
    property real lineWidth: 1.8

    implicitWidth: 40
    implicitHeight: 40

    onPathChanged: requestPaint()
    onColorChanged: requestPaint()
    onWidthChanged: requestPaint()

    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        const s = Math.min(width, height) / 24
        ctx.scale(s, s)
        ctx.lineWidth = lineWidth
        ctx.lineCap = "round"
        ctx.lineJoin = "round"
        ctx.strokeStyle = String(color)
        ctx.path = path
        ctx.stroke()
    }
}
