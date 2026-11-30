import QtQuick
import Rt3Ui

// 8-zone parking sensor view: the car from above, 4 sensors in front and 4
// behind. Each sensor has 3 bands: green (far), orange, red (near). The bands
// light from the outside in up to the obstacle's band; the rest stay dim.
// Drawn in a 300 x 520 coordinate space and scaled to the item size.
// The same drawing is in mockup/simulator.html (pdcSVG); keep them in step.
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

    readonly property var bandColors: ["#E53935", "#F7941D", "#43A047"]   // inner to outer
    readonly property var groups: [
        { cx: 150, cy: 175, sx: 1.0, radii: [[54, 70], [75, 91], [96, 114]],
          ang: [[180, 222], [226, 268], [272, 314], [318, 360]] },
        { cx: 150, cy: 325, sx: 1.3, radii: [[74, 90], [95, 111], [116, 134]],
          ang: [[120, 142], [92, 116], [64, 88], [38, 60]] }
    ]
    // car from above: [svg path, fill, stroke]
    readonly property var carParts: [
        ["M102 202l-12 3q-3 1-2 4l1 3 13-2z", "#C9CED6", ""],
        ["M198 202l12 3q3 1 2 4l-1 3-13-2z", "#C9CED6", ""],
        ["M150 132C120 132 105 141 104 162L102 358Q102 386 124 388H176Q198 386 198 358L196 162C195 141 180 132 150 132Z", "#E6E9EE", "#8E959F"],
        ["M110 152Q115 143 127 140L129 147Q117 149 112 156Z", "#FFF3C4", ""],
        ["M190 152Q185 143 173 140L171 147Q183 149 188 156Z", "#FFF3C4", ""],
        ["M112 198Q150 184 188 198L181 238Q150 231 119 238Z", "#262C36", ""],
        ["M106 208L114 242L114 328L107 338Z", "#3A414C", ""],
        ["M194 208L186 242L186 328L193 338Z", "#3A414C", ""],
        ["M119 242Q150 236 181 242L181 330Q150 334 119 330Z", "#F4F6F8", "#C4C9D0"],
        ["M117 337Q150 342 183 337L188 362Q150 369 112 362Z", "#262C36", ""],
        ["M104 368L118 373L118 382L107 382Z", "#E5383B", ""],
        ["M196 368L182 373L182 382L193 382Z", "#E5383B", ""]
    ]

    function sector(ctx, g, a1, a2, r1, r2) {
        ctx.save()
        ctx.translate(g.cx, g.cy)
        ctx.scale(g.sx, 1)
        ctx.beginPath()
        ctx.arc(0, 0, r2, a1 * Math.PI / 180, a2 * Math.PI / 180, false)
        ctx.arc(0, 0, r1, a2 * Math.PI / 180, a1 * Math.PI / 180, true)
        ctx.closePath()
        ctx.restore()
        ctx.fill()
    }

    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        const s = Math.min(width / 300, height / 520)
        ctx.translate((width - 300 * s) / 2, (height - 520 * s) / 2)
        ctx.scale(s, s)

        if (showPath) {
            const p = ctx.createLinearGradient(0, 390, 0, 520)
            p.addColorStop(0, "rgba(255,159,67,0.5)")
            p.addColorStop(1, "rgba(255,159,67,0)")
            ctx.beginPath()
            ctx.moveTo(122, 390); ctx.quadraticCurveTo(116, 460, 100, 520)
            ctx.lineTo(200, 520); ctx.quadraticCurveTo(184, 460, 178, 390)
            ctx.closePath()
            ctx.fillStyle = p
            ctx.fill()
        }

        const lists = [front, rear]
        for (let gi = 0; gi < 2; gi++) {
            const g = groups[gi]
            for (let i = 0; i < 4; i++) {
                const d = lists[gi][i]
                const range = (i === 0 || i === 3) ? 0.9 : 1.5
                // band of the obstacle: 0 red (near), 1 orange, 2 green (far)
                const hit = d < 0 ? 3 : Math.max(0, Math.min(2, Math.floor(d / range * 3)))
                for (let b = 0; b < 3; b++) {
                    ctx.globalAlpha = off ? 1 : (b >= hit ? 1 : 0.16)
                    ctx.fillStyle = off ? "#1E242E" : bandColors[b]
                    sector(ctx, g, g.ang[i][0], g.ang[i][1], g.radii[b][0], g.radii[b][1])
                }
            }
        }
        ctx.globalAlpha = 1

        for (const part of carParts) {
            ctx.path = part[0]
            ctx.fillStyle = part[1]
            ctx.fill()
            if (part[2] !== "") {
                ctx.lineWidth = 1.5
                ctx.strokeStyle = part[2]
                ctx.stroke()
            }
        }
    }
}
