import QtQuick
import Rt3Ui

// Car settings in two levels: a category list, then its options.
// Values live here for now; later they will be sent to the car over the bus.
ScreenBase {
    id: screen
    title: "Настройки › " + categories[cat].name
    hints: level === 0
        ? [{ k: "▲▼", t: "категория" }, { k: "OK", t: "отвори" }, { k: "ESC", t: "назад" }]
        : [{ k: "▲▼", t: "избор" }, { k: "OK", t: "промени" }, { k: "◄►", t: "стойност" }, { k: "ESC", t: "към категориите" }]

    property int level: 0      // 0 = categories, 1 = options
    property int cat: 0
    property int item: 0
    property var values: ({
        comingHome: true, comingTime: 1, drl: true, ambient: 1,
        autoLock: true, driverOnly: false, lockBeep: true,
        foldMirrors: true, tiltMirror: true, autoWipers: true,
        brightness: 0, units: 0, clock: 0,
        bt: true, wifi: true, autoConnect: true, readAloud: true
    })

    readonly property var categories: [
        { name: "Осветление", items: [
            { id: "comingHome", l: "Coming home", d: "фаровете светят след заключване" },
            { id: "comingTime", l: "Продължителност", d: "колко дълго светят", o: ["30 с", "60 с", "90 с"] },
            { id: "drl", l: "Дневни светлини", d: "при запалване" },
            { id: "ambient", l: "Амбиентно осветление", d: "цвят в салона", o: ["Бяло", "Синьо", "Кехлибар"] } ] },
        { name: "Врати и ключалки", items: [
            { id: "autoLock", l: "Заключване при потегляне", d: "над 15 км/ч" },
            { id: "driverOnly", l: "Само шофьорската врата", d: "второ натискане отключва всички" },
            { id: "lockBeep", l: "Сигнал при заключване", d: "кратък звук и мигачи" } ] },
        { name: "Огледала и чистачки", items: [
            { id: "foldMirrors", l: "Прибиране на огледалата", d: "при заключване" },
            { id: "tiltMirror", l: "Накланяне на дясното огледало", d: "на задна скорост" },
            { id: "autoWipers", l: "Автоматични чистачки", d: "сензор за дъжд" } ] },
        { name: "Дисплей", items: [
            { id: "brightness", l: "Яркост", d: "според светлината навън", o: ["Авто", "Ден", "Нощ"] },
            { id: "units", l: "Мерни единици", d: "разстояние и скорост", o: ["км", "мили"] },
            { id: "clock", l: "Часовник", d: "формат на часа", o: ["24 ч", "12 ч"] } ] },
        { name: "Връзки", items: [
            { id: "bt", l: "Bluetooth", d: "хендсфри, музика, SMS" },
            { id: "wifi", l: "Wi-Fi", d: "Android Auto" },
            { id: "autoConnect", l: "Автоматично свързване", d: "с последния телефон" },
            { id: "readAloud", l: "Четене на съобщения", d: "на глас в движение" } ] }
    ]

    function setValue(id, v) {
        const copy = Object.assign({}, values)
        copy[id] = v
        values = copy
    }

    function handleKey(key, isLong) {
        const items = categories[cat].items
        if (level === 0) {
            switch (key) {
            case Rt3.Up: case Rt3.RotL: cat = Math.max(0, cat - 1); return true
            case Rt3.Down: case Rt3.RotR: cat = Math.min(categories.length - 1, cat + 1); return true
            case Rt3.Ok: case Rt3.Right: level = 1; item = 0; return true
            default: return false
            }
        }
        const it = items[item]
        switch (key) {
        case Rt3.Up: case Rt3.RotL: item = Math.max(0, item - 1); return true
        case Rt3.Down: case Rt3.RotR: item = Math.min(items.length - 1, item + 1); return true
        case Rt3.Ok:
            setValue(it.id, it.o ? (values[it.id] + 1) % it.o.length : !values[it.id])
            return true
        case Rt3.Left: case Rt3.Right:
            if (it.o) {
                setValue(it.id, Math.max(0, Math.min(it.o.length - 1, values[it.id] + (key === Rt3.Right ? 1 : -1))))
                return true
            }
            if (key === Rt3.Left) { level = 0; return true }
            return true
        case Rt3.Esc: level = 0; return true
        default: return false
        }
    }

    Row {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 12

        Card {
            width: 220; height: parent.height
            Column {
                anchors.fill: parent; anchors.margins: 10
                spacing: 4
                Repeater {
                    model: screen.categories
                    Card {
                        required property var modelData
                        required property int index
                        readonly property bool selected: index === screen.cat
                        width: parent.width; height: 48; radius: 10
                        focused: selected && screen.level === 0
                        color: focused ? Theme.focusBg : selected ? "#1C2A3A" : "transparent"
                        border.width: focused ? 3 : 0
                        Text {
                            anchors.left: parent.left; anchors.leftMargin: 14; anchors.verticalCenter: parent.verticalCenter
                            text: modelData.name
                            color: parent.selected ? Theme.fg : Theme.sub
                            font.family: Theme.font; font.pixelSize: 16; font.weight: Font.DemiBold
                        }
                    }
                }
            }
        }

        Column {
            width: parent.width - 232; height: parent.height
            spacing: 10
            Repeater {
                model: screen.categories[screen.cat].items
                Card {
                    required property var modelData
                    required property int index
                    readonly property var value: screen.values[modelData.id]
                    width: parent.width; height: 68; radius: 14
                    focused: screen.level === 1 && index === screen.item
                    Column {
                        anchors.left: parent.left; anchors.leftMargin: 18; anchors.verticalCenter: parent.verticalCenter
                        spacing: 2
                        Text { text: modelData.l; color: Theme.fg; font.family: Theme.font; font.pixelSize: 19; font.weight: Font.DemiBold }
                        Text { text: modelData.d; color: Theme.sub; font.family: Theme.font; font.pixelSize: 14 }
                    }
                    // option value or on/off switch
                    Text {
                        visible: !!modelData.o
                        anchors.right: parent.right; anchors.rightMargin: 18; anchors.verticalCenter: parent.verticalCenter
                        text: modelData.o ? "◄  " + modelData.o[parent.value] + "  ►" : ""
                        color: Theme.fg; font.family: Theme.font; font.pixelSize: 19; font.bold: true
                    }
                    Rectangle {
                        visible: !modelData.o
                        anchors.right: parent.right; anchors.rightMargin: 18; anchors.verticalCenter: parent.verticalCenter
                        width: 56; height: 32; radius: 16
                        color: parent.value ? Theme.accent : "#2F3A49"
                        Rectangle { y: 4; x: parent.parent.value ? 28 : 4; width: 24; height: 24; radius: 12; color: parent.parent.value ? "#07090D" : Theme.sub }
                    }
                }
            }
        }
    }
}
