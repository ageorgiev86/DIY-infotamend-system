import QtQuick
import Rt3Ui

// 8-zone parking sensor view: the car from above, 4 sensors in front and 4
// behind, 6 distance bands each. The band where the obstacle is lights up.
// Drawn in a 300 x 520 coordinate space and scaled to the item size.
Canvas {
    id: canvas
    property var front: [-1, -1, -1, -1]
    property var rear: [-1, -1, -1, -1]
    property bool off: false
    property bool showPath: false

    onFrontChanged: requestPaint()
    onRearChanged: requestPaint()
    onOffChanged: requestPaint()
    onShowPathChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()

    function sector(ctx, cx, cy, a1, a2, r1, r2, color) {
        ctx.save()
        ctx.translate(cx, cy)
        ctx.scale(1.2, 0.9)
        ctx.beginPath()
        ctx.arc(0, 0, r2, a1 * Math.PI / 180, a2 * Math.PI / 180, false)
        ctx.arc(0, 0, r1, a2 * Math.PI / 180, a1 * Math.PI / 180, true)
        ctx.closePath()
        ctx.restore()
        ctx.fillStyle = color
        ctx.fill()
    }

    function roundRect(ctx, x, y, w, h, r) {
        ctx.beginPath()
        ctx.moveTo(x + r, y)
        ctx.lineTo(x + w - r, y); ctx.arcTo(x + w, y, x + w, y + r, r)
        ctx.lineTo(x + w, y + h - r); ctx.arcTo(x + w, y + h, x + w - r, y + h, r)
        ctx.lineTo(x + r, y + h); ctx.arcTo(x, y + h, x, y + h - r, r)
        ctx.lineTo(x, y + r); ctx.arcTo(x, y, x + r, y, r)
        ctx.closePath()
    }

    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        const s = Math.min(width / 300, height / 520)
        ctx.translate((width - 300 * s) / 2, (height - 520 * s) / 2)
        ctx.scale(s, s)

        if (showPath) {
            const g = ctx.createLinearGradient(0, 392, 0, 520)
            g.addColorStop(0, "rgba(255,159,67,0.5)")
            g.addColorStop(1, "rgba(255,159,67,0)")
            ctx.beginPath()
            ctx.moveTo(122, 392); ctx.quadraticCurveTo(116, 460, 100, 520)
            ctx.lineTo(200, 520); ctx.quadraticCurveTo(184, 460, 178, 392)
            ctx.closePath()
            ctx.fillStyle = g
            ctx.fill()
        }

        const groups = [
            { cx: 150, cy: 150, list: front, ang: [[186, 224], [227, 268], [272, 313], [316, 354]] },
            { cx: 150, cy: 370, list: rear, ang: [[136, 174], [92, 133], [47, 88], [6, 44]] }
        ]
        for (const g of groups) {
            for (let i = 0; i < 4; i++) {
                const d = g.list[i]
                const range = (i === 0 || i === 3) ? 0.9 : 1.5
                const hit = d < 0 ? -1 : Math.max(0, Math.min(5, Math.floor(d / range * 6)))
                for (let k = 0; k < 6; k++) {
                    const r1 = 50 + k * 12
                    const color = off ? "#1E242E" : hit < 0 ? "#3A4250" : (k === hit ? Theme.pdcColor(d) : "#232A35")
                    sector(ctx, g.cx, g.cy, g.ang[i][0], g.ang[i][1], r1, r1 + 9, String(color))
                }
            }
        }

        // car body, windows, lights
        ctx.fillStyle = "#C9CED6"
        ctx.fillRect(99, 188, 11, 9); ctx.fillRect(190, 188, 11, 9)
        roundRect(ctx, 110, 130, 80, 260, 18); ctx.fillStyle = "#D5DAE1"; ctx.fill()
        ctx.fillStyle = "#FFF3C4"; ctx.fillRect(116, 134, 17, 5); ctx.fillRect(167, 134, 17, 5)
        ctx.fillStyle = "#1B2230"
        ctx.beginPath(); ctx.moveTo(118, 180); ctx.quadraticCurveTo(150, 166, 182, 180); ctx.lineTo(177, 214); ctx.quadraticCurveTo(150, 206, 123, 214); ctx.closePath(); ctx.fill()
        roundRect(ctx, 121, 218, 58, 96, 8); ctx.fillStyle = "#BAC0C9"; ctx.fill()
        ctx.fillStyle = "#1B2230"
        ctx.beginPath(); ctx.moveTo(122, 320); ctx.quadraticCurveTo(150, 326, 178, 320); ctx.lineTo(182, 348); ctx.quadraticCurveTo(150, 358, 118, 348); ctx.closePath(); ctx.fill()
        ctx.fillStyle = "#E5383B"; ctx.fillRect(116, 382, 17, 4); ctx.fillRect(167, 382, 17, 4)
    }
}
