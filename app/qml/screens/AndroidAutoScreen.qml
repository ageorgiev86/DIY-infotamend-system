import QtQuick
import QtMultimedia
import Rt3Ui

// NAV: Android Auto with the phone's navigation. Shows how far the wireless
// connection got, then the phone's screen. While it is shown, the arrows, OK and
// the centre knob work in Android Auto (hold OK: Google Assistant, ESC: back).
ScreenBase {
    id: screen
    title: "Android Auto"
    readonly property bool projecting: state === "projecting"
    hints: projecting
        ? [{ k: "↻ ▲▼◄►", t: "избор" }, { k: "OK", t: "отвори, задръж: Google" }, { k: "ESC", t: "назад" }, { k: "MENU", t: "начало" }]
        : [{ k: "MENU", t: "начало" }, { k: "ESC", t: "назад" }]

    function handleKey(key, isLong) { return AndroidAuto.handleKey(key, isLong) }

    // the phone draws 800 x 480 with 40 px empty above and below: crop to this area
    VideoOutput {
        id: video
        anchors.fill: parent
        visible: screen.projecting
        fillMode: VideoOutput.PreserveAspectCrop
        Component.onCompleted: AndroidAuto.videoSink = video.videoSink
    }

    readonly property string state: AndroidAuto.state
    readonly property var steps: [
        { id: "bt", t: "Bluetooth: телефонът отваря Android Auto" },
        { id: "wifi", t: "Wi-Fi: телефонът влиза в мрежата " + (AndroidAuto.ssid || "на системата") },
        { id: "tcp", t: "Телефонът се свързва към системата по Wi-Fi" },
        { id: "video", t: "Картината от телефона на екрана" }
    ]
    // how many steps are done
    readonly property int done: state === "handshake" ? 0 : state === "joining" ? 1 : state === "connected" ? 3 : 0
    readonly property int current: state === "handshake" ? 0 : state === "joining" ? 1 : state === "connected" ? (AndroidAuto.projection ? 4 : 3) : -1

    Card {
        id: box
        anchors.fill: parent
        anchors.margins: 14
        visible: !screen.projecting

        readonly property color tone: screen.state === "connected" ? Theme.ok : screen.state === "error" ? Theme.bad : Theme.accent

        Column {
            anchors.centerIn: parent
            width: parent.width - 60
            spacing: 14

            // big glowing navigation sign
            Item {
                anchors.horizontalCenter: parent.horizontalCenter
                width: 96; height: 96
                Repeater {
                    model: 3
                    Rectangle {
                        required property int index
                        anchors.centerIn: parent
                        width: 96 + index * 14; height: width; radius: width / 2
                        color: "transparent"; border.width: 2
                        border.color: box.tone
                        opacity: 0.35 - index * 0.1
                    }
                }
                Rectangle {
                    anchors.fill: parent; radius: 48
                    gradient: Gradient {
                        GradientStop { position: 0; color: Theme.focusTop }
                        GradientStop { position: 1; color: Theme.focusBg }
                    }
                    border.width: 2; border.color: "#7CC4FF"
                }
                Icon {
                    anchors.centerIn: parent; width: 48; height: 48; lineWidth: 2
                    path: "M12 2 20 21 12 16.5 4 21z"
                    color: screen.state === "error" ? Theme.bad : "#FF3B4E"
                }
            }

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: ({ off: "Безжичният Android Auto е изключен",
                         waiting: "Очаква телефона",
                         handshake: (AndroidAuto.phone || "Телефонът") + " отваря Android Auto",
                         joining: (AndroidAuto.phone || "Телефонът") + " влиза в Wi-Fi мрежата",
                         connected: (AndroidAuto.phone || "Телефонът") + " е свързан по Wi-Fi",
                         paused: "Android Auto е спрян",
                         error: "Връзката не стана" })[screen.state] || ""
                color: Theme.fg; font.family: Theme.font; font.pixelSize: 24; font.bold: true
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
                text: screen.state === "off" ? "Включва се с --android-auto (вижте docs/android-auto.md)"
                    : screen.state === "waiting" ? "Телефонът трябва да е сдвоен по Bluetooth и с включен Wi-Fi. Android Auto тръгва сам, щом телефонът се свърже."
                    : screen.state === "connected" && !AndroidAuto.projection ? "Картината от телефона още не е добавена: трябва библиотеката aasdk, която се сглобява на Raspberry Pi."
                    : AndroidAuto.status
                color: screen.state === "error" ? Theme.bad : Theme.sub; font.family: Theme.font; font.pixelSize: 15
            }

            // the four steps of the connection, in a row
            Row {
                visible: screen.state !== "off"
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: 8
                Repeater {
                    model: screen.steps
                    Card {
                        required property var modelData
                        required property int index
                        width: 160; height: 74; radius: 12
                        focused: index === screen.current
                        Rectangle {
                            x: 10; y: 10
                            width: 22; height: 22; radius: 11
                            color: index < screen.done ? Theme.ok : index === screen.current ? Theme.accent : Theme.track
                            Text {
                                anchors.centerIn: parent
                                text: index < screen.done ? "✓" : String(index + 1)
                                color: index < screen.done || index === screen.current ? "#07090D" : Theme.sub
                                font.family: Theme.font; font.pixelSize: 12; font.bold: true
                            }
                        }
                        Text {
                            x: 10; y: 36; width: parent.width - 20
                            text: modelData.t; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
                            color: index < screen.done ? Theme.fg : index === screen.current ? Theme.fg : Theme.sub
                            font.family: Theme.font; font.pixelSize: 12
                        }
                    }
                }
            }
        }
    }
}
