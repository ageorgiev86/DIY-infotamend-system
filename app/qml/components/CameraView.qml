import QtQuick
import QtMultimedia
import Rt3Ui

// Reverse camera picture through Video4Linux: a USB camera, or the usual
// analog car camera through a USB video grabber. Runs only while active.
// "--camera NAME" picks a device by (part of) its name, "--camera-mirror"
// flips the picture for cameras that do not mirror it themselves.
Item {
    id: view
    property bool active: false

    readonly property bool hasDevice: devices.videoInputs.length > 0
    readonly property var cam: loader.item ? loader.item.camera : null
    readonly property bool hasPicture: hasDevice && !!cam && cam.active && cam.error === Camera.NoError
    readonly property string problem: !hasDevice ? "Няма свързана камера"
        : cam && cam.error !== Camera.NoError ? "Камерата не работи: " + cam.errorString
        : ""

    MediaDevices { id: devices }

    function pick() {
        const inputs = devices.videoInputs
        if (cameraName !== "") {
            for (const d of inputs)
                if (d.description.indexOf(cameraName) >= 0 || String(d.id).indexOf(cameraName) >= 0) return d
        }
        return devices.defaultVideoInput
    }

    // The capture pipeline exists only while the picture is shown: no camera
    // work in the background, and nothing to tear down when the app quits
    // (GStreamer could lock up destroying an idle session).
    Loader {
        id: loader
        active: view.active && view.hasDevice
        sourceComponent: CaptureSession {
            camera: Camera {
                cameraDevice: view.pick()
                active: true
            }
            videoOutput: output
        }
    }

    VideoOutput {
        id: output
        anchors.fill: parent
        fillMode: VideoOutput.PreserveAspectCrop
        transform: Scale { origin.x: output.width / 2; xScale: cameraMirror ? -1 : 1 }
    }
}
