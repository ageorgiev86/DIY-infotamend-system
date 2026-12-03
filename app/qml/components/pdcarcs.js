.pragma library
// Parking sensor zones round the car picture (images/pdc-car.png), in a
// 300 x 400 space, drawn as in factory systems (e.g. Ford Focus Mk3): one flat
// zone per sensor, 4 in front and 4 behind (left to right), fanning out from
// the car; the corner zones are shorter. With nothing seen a zone is light grey
// and see-through. With an obstacle it is coloured from the car out to the
// obstacle, with a solid bar where the obstacle is: green far, orange, red near.
// PdcView.qml draws them on a Canvas; mockup/simulator.html has a copy
// (between PDC ARCS markers) that draws them as SVG.

var W = 300, H = 400;
var CAR = { x: 95, y: 78, w: 110, h: 244 };
var IDLE = "#C9CED6", OFF = "#2A313B";
var RANGE = [0.9, 1.5, 1.5, 0.9];        // metres a sensor sees: corners less
var BAR = 0.2;                            // the obstacle bar: this share of the zone's length

// behind the car, left to right: [inner left, inner right, outer left, outer right];
// the inner edges follow the bumper of the car picture
var REAR = [
    [[105, 296], [121, 312], [68, 318], [95, 350]],
    [[123, 314], [149, 322], [104, 390], [149, 397]],
    [[151, 322], [177, 314], [151, 397], [196, 390]],
    [[179, 312], [195, 296], [205, 350], [232, 318]]
];
// in front: the same mirrored top to bottom
var FRONT = REAR.map(function (z) { return z.map(function (p) { return [p[0], H - p[1]]; }); });

function color(d) { return d < 0.4 ? "#E3261F" : d < 0.8 ? "#F7931E" : "#3EC93A"; }

function lerp(a, b, f) { return [a[0] + (b[0] - a[0]) * f, a[1] + (b[1] - a[1]) * f]; }

// the part of zone z between f1 and f2 (0 = at the car, 1 = the far end)
function part(z, f1, f2) {
    return [lerp(z[0], z[2], f1), lerp(z[0], z[2], f2), lerp(z[1], z[3], f2), lerp(z[1], z[3], f1)];
}

// front, rear: 4 distances each in metres (-1 or null = nothing); off: switched off
// -> [{ pts: [[x, y] x4], color, opacity }] in drawing order
function sectors(front, rear, off) {
    var out = [];
    var ends = [[FRONT, front], [REAR, rear]];
    for (var e = 0; e < 2; e++) {
        for (var i = 0; i < 4; i++) {
            var z = ends[e][0][i], d = ends[e][1][i];
            if (off) { out.push({ pts: part(z, 0, 1), color: OFF, opacity: 0.6 }); continue; }
            out.push({ pts: part(z, 0, 1), color: IDLE, opacity: 0.32 });
            if (d === null || d === undefined || d < 0 || d > RANGE[i]) continue;
            var f = Math.max(BAR, d / RANGE[i]);
            out.push({ pts: part(z, 0, f - BAR), color: color(d), opacity: 0.35 });
            out.push({ pts: part(z, f - BAR, f), color: color(d), opacity: 1 });
        }
    }
    return out;
}
