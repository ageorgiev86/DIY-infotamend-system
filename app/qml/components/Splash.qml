import QtQuick

// Start-up picture (--splash) on a black screen, filling it (cut at the edges if
// the shape differs), exactly as the boot theme (plymouth) draws it.
//  - a picture: shown still;
//  - a folder from tools/splash_prep.py: its layers, animated as in the boot theme.
// At start the boot theme has already played the animation, so the finished
// picture takes over from it unseen and fades out. When the ignition comes back
// on (play()), the animation plays from the beginning.
Rectangle {
    id: root
    property url image: ""
    property url dir: ""
    property var spec: ({})
    readonly property bool enabled: image.toString() !== ""
    readonly property bool animated: dir.toString() !== "" && spec.layers !== undefined
    readonly property real srcW: animated ? spec.width : (still.implicitWidth || 1)
    readonly property real srcH: animated ? spec.height : (still.implicitHeight || 1)
    readonly property real k: Math.max(width / srcW, height / srcH)
    readonly property real ox: (width - srcW * k) / 2
    readonly property real oy: (height - srcH * k) / 2
    readonly property var timing: animated ? spec.timing : ({})
    // the moment everything is in and the glint has not started yet
    readonly property real restTime: animated ? timing.glint.start - 0.05 : 0
    property real t: restTime          // animation time, seconds

    color: "black"
    visible: opacity > 0
    opacity: enabled ? 1 : 0

    function ease(start, length) {
        const p = Math.min(Math.max((t - start) / length, 0), 1)
        return 1 - Math.pow(1 - p, 3)
    }

    function play() {
        if (!enabled) return
        fade.stop(); hold.stop(); run.stop()
        opacity = 1
        if (animated) {
            t = 0
            run.to = timing.glint.start + timing.glint.length
            run.duration = run.to * 1000
            run.start()
        } else {
            hold.restart()
        }
    }

    Image {
        id: still
        visible: !root.animated
        source: root.animated ? "" : root.image
        x: root.ox; y: root.oy
        width: root.srcW * root.k; height: root.srcH * root.k
        smooth: true
    }

    Repeater {
        model: root.animated ? root.spec.layers : []
        Image {
            required property var modelData
            readonly property bool line: modelData.kind === "lines"
            readonly property real e: line
                ? root.ease(root.timing.lines.start, root.timing.lines.length)
                : root.ease(root.timing.piece.start + modelData.order * root.timing.piece.step, root.timing.piece.length)
            source: root.dir.toString() + modelData.file
            x: root.ox + (modelData.x + (line ? (modelData.order === 0 ? -1 : 1) * (1 - e) * root.timing.lines.move : 0)) * root.k
            y: root.oy + (modelData.y + (line ? 0 : (1 - e) * root.timing.piece.move)) * root.k
            width: modelData.w * root.k; height: modelData.h * root.k
            opacity: e
            smooth: true
        }
    }

    Image {
        id: glint
        readonly property var box: root.animated ? root.spec.glintBox : null
        readonly property real g: root.animated && box ? root.t - root.timing.glint.start : -1
        readonly property bool on: g >= 0 && (g % root.timing.glint.every) < root.timing.glint.length
        visible: on
        source: on ? root.dir.toString()
                     + root.spec.glint[Math.min(Math.floor((g % root.timing.glint.every) / root.timing.glint.length
                                                           * root.spec.glint.length), root.spec.glint.length - 1)]
                   : ""
        x: box ? root.ox + box.x * root.k : 0
        y: box ? root.oy + box.y * root.k : 0
        width: box ? box.w * root.k : 0
        height: box ? box.h * root.k : 0
        smooth: true
    }

    NumberAnimation { id: run; target: root; property: "t"; from: 0; onFinished: fade.start() }
    Timer { id: hold; interval: 1800; running: root.enabled; onTriggered: fade.start() }
    NumberAnimation {
        id: fade; target: root; property: "opacity"; to: 0; duration: 600
        onFinished: root.t = root.restTime
    }
}
