.pragma library
// Parking sensor arcs round the car picture (images/pdc-car.png), in a
// 300 x 400 space. 4 sensors in front and 4 behind (left to right), each with
// 5 bands from red (near, inner) to green (far, outer). The bands light from
// the outside in up to the obstacle's band; the rest stay dim.
// PdcView.qml draws them on a Canvas; mockup/simulator.html has a copy
// (between PDC ARCS markers) that draws them as SVG.

var W = 300, H = 400;
var CAR = { x: 95, y: 78, w: 110, h: 244 };
var COLORS = ["#E3261F", "#F05A1E", "#F7931E", "#E8D51E", "#3EC93A"];   // inner (near) to outer (far)
var BANDS = 5, R0 = 66, THICK = 9, GAP = 3;
var ENDS = {
    f: { cx: 150, cy: 135, ang: [[180, 222], [226, 268], [272, 314], [318, 360]] },
    r: { cx: 150, cy: 265, ang: [[138, 180], [92, 134], [46, 88], [0, 42]] }
};

// band of the obstacle: 0 (red) .. 4 (green); BANDS when nothing is seen
function hit(d, sensor) {
    if (d === null || d === undefined || d < 0) return BANDS;
    var range = (sensor === 0 || sensor === 3) ? 0.9 : 1.5;
    return Math.max(0, Math.min(BANDS - 1, Math.floor(d / range * BANDS)));
}

// front, rear: 4 distances each in metres (-1 or null = nothing); off: switched off
function sectors(front, rear, off) {
    var out = [];
    var lists = { f: front, r: rear };
    for (var end in ENDS) {
        var e = ENDS[end];
        for (var i = 0; i < 4; i++) {
            var h = hit(lists[end][i], i);
            for (var b = 0; b < BANDS; b++) {
                var r1 = R0 + b * (THICK + GAP);
                out.push({ cx: e.cx, cy: e.cy, a1: e.ang[i][0], a2: e.ang[i][1], r1: r1, r2: r1 + THICK,
                           color: off ? "#2A313B" : COLORS[b], lit: !off && b >= h, dim: !off && b < h });
            }
        }
    }
    return out;
}
