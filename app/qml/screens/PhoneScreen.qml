import QtQuick
import Rt3Ui

// Phone: recent calls or contacts (LIST switches), dialling with the RT3
// digits, call with OK or the green key. Hold OK to let a new phone pair.
ScreenBase {
    id: screen
    title: "Телефон"

    property string mode: "recent"      // "recent" or "contacts"
    property int focusIndex: 0
    property string number: ""
    readonly property var list: mode === "recent" ? Phone.recent : Phone.contacts

    hints: number !== ""
        ? [{ k: "OK", t: "обаждане" }, { k: "C", t: "изтрий цифра" }, { k: "ESC", t: "изчисти" }]
        : [{ k: "▲▼", t: "избор" }, { k: "OK", t: "обаждане" }, { k: "0–9", t: "набиране" },
           { k: "LIST", t: mode === "recent" ? "контакти" : "последни" }, { k: "OK", t: "задръж: нов телефон" }]

    onListChanged: focusIndex = Math.min(focusIndex, Math.max(0, list.length - 1))

    function target() {
        if (number !== "") return number
        return list.length > 0 ? list[focusIndex].number : ""
    }

    function callTarget() {
        const t = target()
        if (t !== "") { Phone.dial(t); number = "" }
    }

    function handleKey(key, isLong) {
        if (isLong && key === Rt3.Ok) { Phone.setPairing(!Phone.pairing); return true }
        if (key >= Rt3.Digit0 && key <= Rt3.Digit9) { number += String(key - Rt3.Digit0); return true }
        switch (key) {
        case Rt3.Star: number += "*"; return true
        case Rt3.Hash: number += "#"; return true
        case Rt3.C: number = number.slice(0, -1); return true
        case Rt3.Up: case Rt3.RotL: focusIndex = Math.max(0, focusIndex - 1); return true
        case Rt3.Down: case Rt3.RotR: focusIndex = Math.min(Math.max(0, list.length - 1), focusIndex + 1); return true
        case Rt3.List: mode = mode === "recent" ? "contacts" : "recent"; focusIndex = 0; return true
        case Rt3.Ok: case Rt3.Green: callTarget(); return true
        case Rt3.Esc: if (number !== "") { number = ""; return true } return false
        }
        return false
    }

    Row {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 12

        Card {
            width: 450; height: parent.height
            clip: true
            Text {
                id: listTitle
                x: 18; y: 12
                text: screen.mode === "recent" ? "Последни обаждания" : "Контакти"
                color: Theme.sub; font.family: Theme.font; font.pixelSize: 15; font.weight: Font.DemiBold
            }
            Text {
                visible: screen.list.length === 0
                anchors.centerIn: parent
                text: Phone.connected ? "Зареждане от телефона…" : "Няма свързан телефон"
                color: Theme.muted; font.family: Theme.font; font.pixelSize: 16
            }
            ListView {
                id: listView
                anchors.top: listTitle.bottom; anchors.topMargin: 8
                anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
                anchors.margins: 10
                model: screen.list
                currentIndex: screen.focusIndex
                highlightMoveDuration: 0
                spacing: 4
                interactive: false
                delegate: Card {
                    required property var modelData
                    required property int index
                    width: listView.width; height: 54; radius: 12
                    focused: index === screen.focusIndex && screen.number === ""
                    border.width: focused ? 3 : 0
                    color: focused ? Theme.focusBg : "transparent"
                    Rectangle {
                        id: avatar
                        x: 10; anchors.verticalCenter: parent.verticalCenter
                        width: 40; height: 40; radius: 20; color: "#1F3547"
                        Text { anchors.centerIn: parent; text: (modelData.name || "?").charAt(0); color: "#8ACFFF"; font.family: Theme.font; font.pixelSize: 16; font.bold: true }
                    }
                    Column {
                        anchors.left: avatar.right; anchors.leftMargin: 12; anchors.right: timeText.left; anchors.rightMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        Text { width: parent.width; elide: Text.ElideRight; text: modelData.name || modelData.number; color: Theme.fg; font.family: Theme.font; font.pixelSize: 18; font.weight: Font.DemiBold }
                        Text {
                            text: screen.mode === "contacts" ? modelData.number
                                : modelData.kind === "missed" ? "Пропуснато" : modelData.kind === "out" ? "Изходящо" : "Входящо"
                            color: modelData.kind === "missed" ? "#FF8A8E" : Theme.sub; font.family: Theme.font; font.pixelSize: 13
                        }
                    }
                    Text {
                        id: timeText
                        anchors.right: parent.right; anchors.rightMargin: 12; anchors.verticalCenter: parent.verticalCenter
                        text: modelData.time || ""
                        color: Theme.sub; font.family: Theme.font; font.pixelSize: 14
                    }
                }
            }
        }

        Column {
            width: parent.width - 462; height: parent.height
            spacing: 12

            Card {
                width: parent.width; height: 96
                Column {
                    anchors.left: parent.left; anchors.leftMargin: 16; anchors.verticalCenter: parent.verticalCenter
                    spacing: 6
                    Row {
                        spacing: 10
                        Rectangle { width: 10; height: 10; radius: 5; anchors.verticalCenter: parent.verticalCenter; color: Phone.connected ? Theme.ok : Theme.muted }
                        Text { text: Phone.connected ? Phone.deviceName : "Няма свързан телефон"; color: Theme.fg; font.family: Theme.font; font.pixelSize: 18; font.weight: Font.DemiBold }
                    }
                    Text {
                        text: Phone.status !== "" ? Phone.status
                            : Phone.connected ? "Bluetooth хендсфри" + (Phone.battery >= 0 ? " · батерия " + Phone.battery + " %" : "")
                            : "Задръжте OK, за да свържете нов телефон"
                        color: Phone.pairing ? Theme.accent : Theme.sub; font.family: Theme.font; font.pixelSize: 14
                    }
                }
            }

            Card {
                width: parent.width; height: parent.height - 108
                Column {
                    anchors.fill: parent; anchors.margins: 16
                    spacing: 10
                    Text { text: "Набиране с цифрите на RT3"; color: Theme.sub; font.family: Theme.font; font.pixelSize: 14 }
                    Text {
                        text: screen.number !== "" ? screen.number : "—"
                        color: screen.number !== "" ? Theme.fg : "#56606E"
                        font.family: Theme.font; font.pixelSize: 30; font.bold: true; font.letterSpacing: 1
                    }
                }
                Row {
                    anchors.left: parent.left; anchors.bottom: parent.bottom; anchors.margins: 16
                    spacing: 8
                    Kb { text: "OK"; textColor: Theme.ok }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: screen.target() !== "" ? "обаждане до " + (screen.number !== "" ? screen.number : screen.list[screen.focusIndex].name) : ""
                        color: "#C5CDD8"; font.family: Theme.font; font.pixelSize: 14
                    }
                }
            }
        }
    }
}
