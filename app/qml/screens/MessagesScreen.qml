import QtQuick
import Rt3Ui

// SMS from the phone. ▲▼ conversation, OK / TA reads aloud, 1-3 quick reply,
// green key calls. While driving the text is hidden and only read aloud.
ScreenBase {
    id: screen
    title: "Съобщения"

    property int focusIndex: 0
    property string focusNumber: ""     // keeps the focus on the same conversation when the list reorders
    readonly property var convs: Phone.conversations
    readonly property var current: convs.length > 0 ? convs[Math.min(focusIndex, convs.length - 1)] : null
    readonly property var quick: ["Шофирам, ще се обадя по-късно.", "Идвам след 10 минути.", "Добре, разбрах."]

    hints: [{ k: "▲▼", t: "разговор" }, { k: "OK", t: "прочети" }, { k: "1–3", t: "отговор" }, { k: "Зелен", t: "обади се" }]

    onConvsChanged: {
        const idx = convs.findIndex(c => c.number === focusNumber)
        focusIndex = idx >= 0 ? idx : Math.min(focusIndex, Math.max(0, convs.length - 1))
        if (convs.length > 0) focusNumber = convs[focusIndex].number
    }
    // marking as read changes the list, so it waits until the current update is done
    function markCurrentRead() { if (visible) Qt.callLater(Phone.markRead, focusIndex) }
    onVisibleChanged: markCurrentRead()
    onFocusIndexChanged: {
        if (convs.length > 0) focusNumber = convs[focusIndex].number
        markCurrentRead()
    }

    function lastIncoming(c) {
        if (!c) return null
        for (let i = c.messages.length - 1; i >= 0; i--)
            if (!c.messages[i].me) return c.messages[i]
        return null
    }

    function readAloud() {
        const m = lastIncoming(current)
        if (m) Speech.say(current.name + " пише: " + m.text)
        Phone.markRead(focusIndex)
    }

    function callCurrent() { if (current) Phone.dial(current.number) }

    function handleKey(key, isLong) {
        const reply = key - Rt3.Digit1
        if (reply >= 0 && reply < 3) {
            if (current) Phone.sendMessage(focusIndex, quick[reply])
            return true
        }
        switch (key) {
        case Rt3.Up: case Rt3.RotL: focusIndex = Math.max(0, focusIndex - 1); return true
        case Rt3.Down: case Rt3.RotR: focusIndex = Math.min(Math.max(0, convs.length - 1), focusIndex + 1); return true
        case Rt3.Ok: case Rt3.Ta: readAloud(); return true
        case Rt3.Green: callCurrent(); return true
        }
        return false
    }

    Row {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 12

        Card {
            width: 280; height: parent.height
            clip: true
            Text {
                visible: screen.convs.length === 0
                anchors.centerIn: parent
                text: Phone.connected ? "Няма съобщения" : "Няма свързан телефон"
                color: Theme.muted; font.family: Theme.font; font.pixelSize: 16
            }
            ListView {
                id: convList
                anchors.fill: parent; anchors.margins: 10
                model: screen.convs
                currentIndex: screen.focusIndex
                highlightMoveDuration: 0
                interactive: false
                spacing: 4
                delegate: Card {
                    required property var modelData
                    required property int index
                    readonly property var last: modelData.messages[modelData.messages.length - 1]
                    width: convList.width; height: 62; radius: 12
                    focused: index === screen.focusIndex
                    border.width: focused ? 3 : 0
                    color: focused ? Theme.focusBg : "transparent"
                    Column {
                        anchors.left: parent.left; anchors.right: parent.right; anchors.margins: 12
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 2
                        Item {
                            width: parent.width; height: nameText.height
                            Text { id: nameText; width: parent.width - 20; elide: Text.ElideRight; text: modelData.name; color: Theme.fg; font.family: Theme.font; font.pixelSize: 18; font.weight: Font.DemiBold }
                            Rectangle { visible: modelData.unread; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; width: 10; height: 10; radius: 5; color: Theme.accent }
                        }
                        Text {
                            width: parent.width; elide: Text.ElideRight
                            text: (parent.parent.last.time ? parent.parent.last.time + " · " : "") + parent.parent.last.text
                            color: Theme.sub; font.family: Theme.font; font.pixelSize: 13
                        }
                    }
                }
            }
        }

        Card {
            width: parent.width - 292; height: parent.height
            visible: screen.current !== null
            Column {
                anchors.fill: parent; anchors.margins: 18
                spacing: 12
                Item {
                    width: parent.width; height: 26
                    Text { text: screen.current ? screen.current.name : ""; color: Theme.fg; font.family: Theme.font; font.pixelSize: 20; font.bold: true }
                    Text {
                        anchors.right: parent.right
                        readonly property var m: screen.lastIncoming(screen.current)
                        text: m ? m.time : ""
                        color: Theme.sub; font.family: Theme.font; font.pixelSize: 14
                    }
                }
                Text {
                    width: parent.width
                    visible: !Car.driving
                    wrapMode: Text.WordWrap
                    maximumLineCount: 4
                    elide: Text.ElideRight
                    readonly property var m: screen.lastIncoming(screen.current)
                    text: m ? m.text : ""
                    color: Theme.fg; font.family: Theme.font; font.pixelSize: 24; font.weight: Font.Medium
                }
                Column {
                    visible: Car.driving
                    spacing: 6
                    Text { text: "Текстът е скрит в движение"; color: "#C5CDD8"; font.family: Theme.font; font.pixelSize: 20; font.weight: Font.DemiBold }
                    Text { text: "Натиснете OK или TA/PTY, за да го чуете."; color: Theme.sub; font.family: Theme.font; font.pixelSize: 15 }
                }
            }
            Column {
                anchors.left: parent.left; anchors.bottom: parent.bottom; anchors.margins: 18
                spacing: 7
                Text { text: "Бърз отговор с цифра:"; color: Theme.sub; font.family: Theme.font; font.pixelSize: 13 }
                Repeater {
                    model: screen.quick
                    Row {
                        required property string modelData
                        required property int index
                        spacing: 10
                        Kb { text: String(index + 1); anchors.verticalCenter: parent.verticalCenter }
                        Text { text: modelData; color: Theme.fg; font.family: Theme.font; font.pixelSize: 16; anchors.verticalCenter: parent.verticalCenter }
                    }
                }
            }
        }
    }
}
