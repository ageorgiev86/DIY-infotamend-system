import QtQuick
import Rt3Ui
import "climatescene.js" as Scene

// Dual-zone climate picture (climatescene.js), scaled to the item size.
Canvas {
    id: view
    property var climate: Car.climate
    property string hi: ""          // field that just changed gets a frame
    property bool compact: false    // larger labels for the small pop-up
    property color bg: Theme.bg     // background behind the picture (outlines the arms)

    onClimateChanged: requestPaint()
    onHiChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()

    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        const s = Math.min(width / Scene.W, height / Scene.H)
        ctx.translate((width - Scene.W * s) / 2, (height - Scene.H * s) / 2)
        ctx.scale(s, s)
        ctx.translate(0, -Scene.Y0)
        ctx.lineCap = "round"
        ctx.lineJoin = "round"
        const items = Scene.scene(climate, { hi: hi, bg: String(bg), compact: compact })
        for (const it of items) {
            ctx.save()
            ctx.globalAlpha = it.alpha === undefined ? 1 : it.alpha
            if (it.glow) {
                ctx.shadowColor = it.glow
                ctx.shadowBlur = 14
            }
            if (it.t === "text") {
                ctx.font = (it.bold ? "bold " : "") + it.size + "px \"" + Theme.font + "\""
                ctx.textAlign = it.align
                ctx.textBaseline = "middle"
                ctx.fillStyle = it.color
                ctx.fillText(it.s, it.x, it.y)
            } else {
                let paint = it.stroke || it.fill
                if (it.grad) {
                    paint = ctx.createLinearGradient(it.grad.x1, it.grad.y1, it.grad.x2, it.grad.y2)
                    paint.addColorStop(0, Qt.rgba(0, 0, 0, 0))
                    paint.addColorStop(1, it.grad.c2)
                }
                ctx.path = it.d
                if (it.fill) {
                    ctx.fillStyle = it.stroke ? it.fill : paint
                    ctx.fill()
                }
                if (it.stroke) {
                    ctx.lineWidth = it.w
                    ctx.strokeStyle = paint
                    ctx.stroke()
                }
            }
            ctx.restore()
        }
    }
}
