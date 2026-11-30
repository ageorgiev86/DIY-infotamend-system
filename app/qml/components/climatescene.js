.pragma library
// Climate scene: driver and passenger seated facing each other, air arrows
// to head, chest and feet, digital temperatures, fan and windshield.
// Returns a list of drawing items in a 1376 x 530 space (y from 50 to 580):
//   { t: "path", d, fill, stroke, w, alpha, glow, grad: { x1, y1, x2, y2, c1, c2 } }
//   { t: "text", s, x, y, size, color, bold, align }
// ClimateView.qml draws it on a Canvas; mockup/simulator.html has a copy of
// this file (between CLIMATE SCENE markers) that draws it as SVG.

var W = 1376, Y0 = 50, H = 530;
var ACCENT = "#4FB8FF", IDLE = "#59626E", FRAME = "#454D58";
var COLD = ["#4FA8E8", "#2B5C82"], WARM = ["#F05A2E", "#8C3A24"], MILD = ["#C9D0D9", "#5A6270"];

function zoneColors(t) { return t <= 21.5 ? COLD : t >= 22.5 ? WARM : MILD; }

function mix(a, b, k) {
    function ch(s, i) { return parseInt(s.substr(1 + 2 * i, 2), 16); }
    var out = "#";
    for (var i = 0; i < 3; i++) {
        var v = Math.round(ch(a, i) + (ch(b, i) - ch(a, i)) * k);
        out += (v < 16 ? "0" : "") + v.toString(16);
    }
    return out;
}

function ellipse(cx, cy, rx, ry) {
    var k = 0.5523, ox = rx * k, oy = ry * k;
    return "M" + (cx - rx) + " " + cy +
        "C" + (cx - rx) + " " + (cy - oy) + " " + (cx - ox) + " " + (cy - ry) + " " + cx + " " + (cy - ry) +
        "C" + (cx + ox) + " " + (cy - ry) + " " + (cx + rx) + " " + (cy - oy) + " " + (cx + rx) + " " + cy +
        "C" + (cx + rx) + " " + (cy + oy) + " " + (cx + ox) + " " + (cy + ry) + " " + cx + " " + (cy + ry) +
        "C" + (cx - ox) + " " + (cy + ry) + " " + (cx - rx) + " " + (cy + oy) + " " + (cx - rx) + " " + cy + "Z";
}

function roundRect(x, y, w, h, r) {
    return "M" + (x + r) + " " + y + "L" + (x + w - r) + " " + y + "Q" + (x + w) + " " + y + " " + (x + w) + " " + (y + r) +
        "L" + (x + w) + " " + (y + h - r) + "Q" + (x + w) + " " + (y + h) + " " + (x + w - r) + " " + (y + h) +
        "L" + (x + r) + " " + (y + h) + "Q" + x + " " + (y + h) + " " + x + " " + (y + h - r) +
        "L" + x + " " + (y + r) + "Q" + x + " " + y + " " + (x + r) + " " + y + "Z";
}

// Path from a template of commands and x/y pairs, mirrored for the passenger.
function P(mirror, parts) {
    var s = "";
    for (var i = 0; i < parts.length; i++) {
        var p = parts[i];
        if (typeof p === "string") s += p;
        else s += (mirror ? W - p[0] : p[0]) + " " + p[1] + " ";
    }
    return s;
}

function person(out, mirror, colors, bg, driver) {
    var body = colors[0], seat = colors[1];
    out.push({ t: "path", fill: seat, d: P(mirror, ["M", [88, 192], "Q", [92, 176], [112, 176], "Q", [134, 178], [132, 200], "L", [128, 248], "Q", [110, 256], [92, 250], "Z"]) });
    out.push({ t: "path", fill: seat, d: P(mirror, ["M", [90, 262], "Q", [112, 255], [134, 262], "L", [162, 335], "L", [196, 450], "Q", [184, 470], [152, 470], "L", [128, 470], "Q", [106, 468], [104, 445], "L", [86, 300], "Z"]) });
    out.push({ t: "path", fill: seat, d: P(mirror, ["M", [128, 452], "L", [330, 452], "Q", [352, 458], [346, 480], "Q", [340, 500], [318, 500], "L", [150, 500], "Q", [124, 498], [124, 474], "Z"]) });
    out.push({ t: "path", fill: bg, stroke: body, w: 7, d: ellipse(mirror ? W - 150 : 150, 482, 17, 17) });
    out.push({ t: "path", fill: body, d: P(mirror, ["M", [146, 264], "Q", [176, 250], [208, 264], "L", [226, 305], "Q", [236, 380], [238, 444], "L", [168, 452], "Q", [150, 380], [142, 300], "Z"]) });
    out.push({ t: "path", stroke: body, w: 60, d: P(mirror, ["M", [192, 440], "L", [336, 426]]) });
    out.push({ t: "path", stroke: body, w: 42, d: P(mirror, ["M", [336, 432], "L", [388, 528]]) });
    out.push({ t: "path", stroke: body, w: 26, d: P(mirror, ["M", [384, 536], "L", [446, 542]]) });
    out.push({ t: "path", fill: body, d: P(mirror, ["M", [162, 236], "L", [190, 236], "L", [194, 262], "L", [166, 262], "Z"]) });
    out.push({ t: "path", fill: body, d: ellipse(mirror ? W - 176 : 176, 206, 34, 40) });
    out.push({ t: "path", fill: body, d: P(mirror, ["M", [204, 196], "L", [219, 214], "L", [204, 219], "Z"]) });
    if (driver)
        out.push({ t: "path", stroke: seat, w: 16, d: P(mirror, ["M", [318, 384], "L", [362, 292]]) });
    var arm = driver ? ["M", [188, 288], "L", [222, 372], "L", [330, 344]] : ["M", [188, 288], "L", [214, 380], "L", [304, 404]];
    out.push({ t: "path", stroke: bg, w: 40, d: P(mirror, arm) });
    out.push({ t: "path", stroke: body, w: 26, d: P(mirror, arm) });
}

function arrow(out, mirror, from, to, color, on) {
    var x1 = mirror ? W - from[0] : from[0], x2 = mirror ? W - to[0] : to[0];
    var y1 = from[1], y2 = to[1];
    var a = Math.atan2(y2 - y1, x2 - x1), L = 30, S = 24;
    var bx = x2 - L * Math.cos(a), by = y2 - L * Math.sin(a);
    var head = "M" + x2.toFixed(1) + " " + y2.toFixed(1) +
        "L" + (bx + S * Math.sin(a)).toFixed(1) + " " + (by - S * Math.cos(a)).toFixed(1) +
        "L" + (bx - S * Math.sin(a)).toFixed(1) + " " + (by + S * Math.cos(a)).toFixed(1) + "Z";
    var alpha = on ? 1 : 0.1;
    out.push({ t: "path", alpha: alpha, w: 14, d: "M" + x1 + " " + y1 + "L" + bx.toFixed(1) + " " + by.toFixed(1),
               stroke: color, grad: { x1: x1, y1: y1, x2: bx, y2: by, c1: color + "00", c2: color } });
    out.push({ t: "path", alpha: alpha, fill: color, d: head });
}

// Seven-segment digits. Returns the text width; align "right" or "left" of x.
var SEGS = { "0": "abcdef", "1": "bc", "2": "abged", "3": "abgcd", "4": "fgbc", "5": "afgcd",
             "6": "afgedc", "7": "abc", "8": "abcdefg", "9": "abcdfg", "-": "g" };
function digits(out, text, x, y, color, align) {
    var w = 54, h = 104, t = 13, gap = 20, dot = 30;
    var width = 0;
    for (var i = 0; i < text.length; i++) width += text[i] === "." ? dot : (width > 0 && text[i - 1] !== "." ? gap : 0) + w;
    var px = align === "right" ? x - width : x;
    function hs(y0, x0, x1) {
        return "M" + (x0 + t / 2) + " " + y0 + "L" + (x0 + t) + " " + (y0 - t / 2) + "L" + (x1 - t) + " " + (y0 - t / 2) +
            "L" + (x1 - t / 2) + " " + y0 + "L" + (x1 - t) + " " + (y0 + t / 2) + "L" + (x0 + t) + " " + (y0 + t / 2) + "Z";
    }
    function vs(x0, y0, y1) {
        return "M" + x0 + " " + (y0 + t / 2) + "L" + (x0 + t / 2) + " " + (y0 + t) + "L" + (x0 + t / 2) + " " + (y1 - t) +
            "L" + x0 + " " + (y1 - t / 2) + "L" + (x0 - t / 2) + " " + (y1 - t) + "L" + (x0 - t / 2) + " " + (y0 + t) + "Z";
    }
    for (var j = 0; j < text.length; j++) {
        var c = text[j];
        if (c === ".") {
            out.push({ t: "path", fill: color, glow: color, d: roundRect(px + 7, y + h - t / 2 - 2, t + 2, t + 2, 3) });
            px += dot;
            continue;
        }
        if (j > 0 && text[j - 1] !== ".") px += gap;
        var xl = px + t / 2, xr = px + w - t / 2, ym = y + h / 2;
        var seg = { a: hs(y, xl, xr), g: hs(ym, xl, xr), d: hs(y + h, xl, xr),
                    f: vs(xl, y, ym), b: vs(xr, y, ym), e: vs(xl, ym, y + h), c: vs(xr, ym, y + h) };
        var lit = SEGS[c] || "";
        var on = "", off = "";
        for (var k in seg) { if (lit.indexOf(k) >= 0) on += seg[k]; else off += seg[k]; }
        if (off) out.push({ t: "path", fill: color, alpha: 0.045, d: off });
        if (on) out.push({ t: "path", fill: color, glow: color, d: on });
        px += w;
    }
    return width;
}

// Windshield with three demist arrows, centred at cx, cy; k = size (1 = 222 wide).
function windshield(out, cx, cy, k, color, glow, width) {
    function X(x) { return (cx + x * k).toFixed(1); }
    function Y(y) { return (cy + y * k).toFixed(1); }
    out.push({ t: "path", stroke: color, w: width, glow: glow,
               d: "M" + X(-111) + " " + Y(-60) + "Q" + X(0) + " " + Y(-85) + " " + X(111) + " " + Y(-60) +
                  "L" + X(77) + " " + Y(60) + "Q" + X(0) + " " + Y(48) + " " + X(-77) + " " + Y(60) + "Z" });
    var waves = "";
    for (var wx = -38; wx <= 38; wx += 38)
        waves += "M" + X(wx) + " " + Y(41) + "Q" + X(wx - 12) + " " + Y(23) + " " + X(wx) + " " + Y(5) +
                 "Q" + X(wx + 12) + " " + Y(-13) + " " + X(wx) + " " + Y(-31) +
                 "M" + X(wx - 12) + " " + Y(-19) + "L" + X(wx) + " " + Y(-37) + "L" + X(wx + 12) + " " + Y(-19);
    out.push({ t: "path", stroke: color, w: width * 0.7, glow: glow, d: waves });
}

// c: Car.climate (left, right, fan, auto, recirc, distLeft, distRight,
// frontDefrost, rearDefrost). opts: { hi: field that just changed, bg, compact }
function scene(c, opts) {
    var out = [], bg = opts.bg || "#0B0E13";
    var zones = [
        { mirror: false, t: c.left, dist: String(c.distLeft || ""), driver: true },
        { mirror: true, t: c.right, dist: String(c.distRight || ""), driver: false }
    ];
    for (var i = 0; i < 2; i++) {
        var z = zones[i], col = zoneColors(z.t);
        if (z.dist === "стъкло") {
            // blowing only at the windshield: the glass takes the person's place
            windshield(out, z.mirror ? W - 228 : 228, 420, 1.1, col[0], col[0], 12);
            continue;
        }
        var face = z.dist.indexOf("лице") >= 0, feet = z.dist.indexOf("крака") >= 0;
        arrow(out, z.mirror, [338, 252], [228, 198], col[0], face);
        arrow(out, z.mirror, [348, 292], [232, 292], col[0], face);
        arrow(out, z.mirror, [500, 422], [412, 506], col[0], feet);
        person(out, z.mirror, col, bg, z.driver);
    }

    // windshield with the demist arrows
    windshield(out, 688, 155, 1, c.frontDefrost ? "#F2F4F7" : IDLE, c.frontDefrost ? "#FFFFFF" : "", 10);

    // temperatures
    var lc = zoneColors(c.left)[0], rc = zoneColors(c.right)[0];
    digits(out, Number(c.left).toFixed(1), 600, 286, lc, "right");
    var rw = digits(out, Number(c.right).toFixed(1), 776, 286, rc, "left");
    out.push({ t: "text", s: "°C", x: 776 + rw + 8, y: 316, size: 30, color: rc, bold: true, align: "left" });

    // fan
    out.push({ t: "path", stroke: FRAME, w: 4, d: roundRect(635, 284, 106, 106, 16) });
    var fanOn = c.fan > 0, blades = "";
    for (var b = 0; b < 4; b++) {
        var a = (b * 90 + 20) * Math.PI / 180, ca = Math.cos(a), sa = Math.sin(a);
        var R = function (x, y) { return (688 + x * ca - y * sa).toFixed(1) + " " + (337 + x * sa + y * ca).toFixed(1); };
        blades += "M" + R(0, 0) + "C" + R(-20, -14) + " " + R(-18, -40) + " " + R(0, -40) + "C" + R(16, -40) + " " + R(16, -16) + " " + R(0, 0) + "Z";
    }
    out.push({ t: "path", fill: fanOn ? ACCENT : IDLE, glow: fanOn ? ACCENT : "", d: blades });
    out.push({ t: "path", fill: bg, d: ellipse(688, 337, 8, 8) });

    out.push({ t: "path", stroke: FRAME, w: 4, d: roundRect(578, 404, 220, 70, 14) });
    for (var n = 0; n < 7; n++) {
        var bh = 18 + n * 6, x = 598 + n * 27;
        var on = n < c.fan;
        out.push({ t: "path", fill: on ? mix(COLD[0], WARM[0], n / 6) : "#2E353F", glow: on ? mix(COLD[0], WARM[0], n / 6) : "",
                   d: roundRect(x, 458 - bh, 18, bh, 3) });
    }

    // recirculation and the rear window are not drawn: they show in a pop-up when changed
    if (c.auto)
        out.push({ t: "text", s: "AUTO", x: 688, y: 510, size: opts.compact ? 40 : 32, bold: true, align: "center", color: ACCENT });

    // frame around what just changed
    var boxes = { l: [400, 262, 216, 156], r: [762, 262, 270, 156], fan: [560, 270, 256, 270],
                  front: [556, 58, 264, 176],
                  dl: [66, 158, 400, 410], dr: [W - 466, 158, 400, 410] };
    if (opts.hi && boxes[opts.hi]) {
        var bx = boxes[opts.hi];
        out.push({ t: "path", stroke: ACCENT, w: 5, d: roundRect(bx[0], bx[1], bx[2], bx[3], 22) });
    }
    return out;
}
