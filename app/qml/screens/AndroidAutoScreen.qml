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
        anchors.fill: parent
        anchors.margins: 14
        visible: !screen.projecting

        Column {
            anchors.left: parent.left; anchors.leftMargin: 34
            anchors.right: parent.right; anchors.rightMargin: 34
            anchors.verticalCenter: parent.verticalCenter
            spacing: 14

            Row {
                spacing: 14
                Rectangle {
                    width: 56; height: 56; radius: 16
                    color: screen.state === "connected" ? "#123222" : screen.state === "error" ? "#3A1A1C" : Theme.raised
                    Icon {
                        anchors.centerIn: parent; width: 32; height: 32
                        path: "M3 11 22 2l-9 19-2-8z"
                        color: screen.state === "connected" ? Theme.ok : screen.state === "error" ? Theme.bad : Theme.accent
                    }
                }
                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 2
                    Text {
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
                        width: screen.width - 200; wrapMode: Text.WordWrap
                        text: screen.state === "off" ? "Включва се с --android-auto (вижте docs/android-auto.md)"
                            : screen.state === "waiting" ? "Телефонът трябва да е сдвоен по Bluetooth и с включен Wi-Fi. Android Auto тръгва сам, щом телефонът се свърже."
                            : screen.state === "connected" && !AndroidAuto.projection ? "Картината от телефона още не е добавена: трябва библиотеката aasdk, която се сглобява на Raspberry Pi."
                            : AndroidAuto.status
                        color: screen.state === "error" ? Theme.bad : Theme.sub; font.family: Theme.font; font.pixelSize: 15
                    }
                }
            }

            Column {
                visible: screen.state !== "off"
                spacing: 8
                Repeater {
                    model: screen.steps
                    Row {
                        required property var modelData
                        required property int index
                        spacing: 10
                        Rectangle {
                            width: 22; height: 22; radius: 11
                            anchors.verticalCenter: parent.verticalCenter
                            color: index < screen.done ? Theme.ok : index === screen.current ? Theme.accent : "#2A3442"
                            Text {
                                anchors.centerIn: parent
                                text: index < screen.done ? "✓" : String(index + 1)
                                color: index < screen.done || index === screen.current ? "#07090D" : Theme.sub
                                font.family: Theme.font; font.pixelSize: 12; font.bold: true
                            }
                        }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: modelData.t
                            color: index < screen.done ? Theme.fg : index === screen.current ? Theme.accent : Theme.sub
                            font.family: Theme.font; font.pixelSize: 16
                        }
                    }
                }
            }
        }
    }
}
