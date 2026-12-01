import QtQuick
import Rt3Ui
import "pdcarcs.js" as Arcs

// 8-zone parking sensor view: the car (from the photo, mockup/source/c5-top.png,
// made by app/tools/pdc_car.py) with 5 coloured bands per sensor drawn round it
// (pdcarcs.js). Lit bands glow; the others stay dim; grey when switched off.
Item {
    id: view
    property var front: [-1, -1, -1, -1]
    property var rear: [-1, -1, -1, -1]
    property bool off: false
    property bool showPath: false

    readonly property real s: Math.min(width / Arcs.W, height / Arcs.H)
    readonly property real ox: (width - Arcs.W * s) / 2
    readonly property real oy: (height - Arcs.H * s) / 2

    Canvas {
        id: canvas
        anchors.fill: parent
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            ctx.translate(view.ox, view.oy)
            ctx.scale(view.s, view.s)
            if (view.showPath) {
                const c = Arcs.CAR
                const g = ctx.createLinearGradient(0, c.y + c.h - 6, 0, Arcs.H)
                g.addColorStop(0, "rgba(255,159,67,0.5)")
                g.addColorStop(1, "rgba(255,159,67,0)")
                ctx.fillStyle = g
                ctx.fillRect(c.x + c.w * 0.2, c.y + c.h - 6, c.w * 0.6, Arcs.H - c.y - c.h + 6)
            }
            for (const p of Arcs.sectors(view.front, view.rear, view.off)) {
                ctx.save()
                ctx.globalAlpha = p.dim ? 0.14 : 1
                if (p.lit) {
                    ctx.shadowColor = p.color
                    ctx.shadowBlur = 10 * view.s
                }
                ctx.beginPath()
                ctx.arc(p.cx, p.cy, p.r2, p.a1 * Math.PI / 180, p.a2 * Math.PI / 180, false)
                ctx.arc(p.cx, p.cy, p.r1, p.a2 * Math.PI / 180, p.a1 * Math.PI / 180, true)
                ctx.closePath()
                ctx.fillStyle = p.color
                ctx.fill()
                ctx.restore()
            }
        }
    }

    Image {
        x: view.ox + Arcs.CAR.x * view.s
        y: view.oy + Arcs.CAR.y * view.s
        width: Arcs.CAR.w * view.s
        height: Arcs.CAR.h * view.s
        source: "../images/pdc-car.png"
        smooth: true; mipmap: true
    }

    onFrontChanged: canvas.requestPaint()
    onRearChanged: canvas.requestPaint()
    onOffChanged: canvas.requestPaint()
    onShowPathChanged: canvas.requestPaint()
    onWidthChanged: canvas.requestPaint()
    onHeightChanged: canvas.requestPaint()
}
