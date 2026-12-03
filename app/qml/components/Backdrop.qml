import QtQuick
import Rt3Ui

// Screen background: deep navy with soft blue light from the bottom and thin
// light streaks, as in the design picture. Painted once (and when resized).
Canvas {
    id: bg
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onPaint: {
        const ctx = getContext("2d")
        const w = width, h = height
        ctx.reset()
        let g = ctx.createLinearGradient(0, 0, 0, h)
        g.addColorStop(0, "#030814")
        g.addColorStop(0.55, "#06142B")
        g.addColorStop(1, "#041026")
        ctx.fillStyle = g
        ctx.fillRect(0, 0, w, h)

        // glow from below the middle
        g = ctx.createRadialGradient(w * 0.5, h * 1.05, 10, w * 0.5, h * 1.05, w * 0.65)
        g.addColorStop(0, "rgba(40,120,255,0.35)")
        g.addColorStop(0.5, "rgba(20,70,180,0.12)")
        g.addColorStop(1, "rgba(0,0,0,0)")
        ctx.fillStyle = g
        ctx.fillRect(0, 0, w, h)

        // light streaks
        function streak(y0, y1, y2, a, lw) {
            ctx.beginPath()
            ctx.moveTo(-20, y0)
            ctx.bezierCurveTo(w * 0.3, y1, w * 0.65, y2, w + 20, y0 * 0.6 + y2 * 0.4)
            ctx.strokeStyle = "rgba(80,170,255," + a + ")"
            ctx.lineWidth = lw
            ctx.stroke()
        }
        streak(h * 0.78, h * 0.62, h * 0.86, 0.10, 6)
        streak(h * 0.80, h * 0.64, h * 0.88, 0.22, 1.2)
        streak(h * 0.40, h * 0.55, h * 0.30, 0.06, 5)
        streak(h * 0.42, h * 0.57, h * 0.31, 0.14, 1)
    }
}
