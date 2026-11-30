import QtQuick
import QtQuick.Window
import Rt3Ui

// The whole 800 x 480 screen: status bar, current screen, hint bar, and the
// layers above them (parking, pop-up window, night mode / screen off).
// Global RT3 keys are handled here; the rest go to the current screen.
Window {
    id: win
    width: Theme.screenWidth
    height: Theme.screenHeight
    visible: true
    visibility: startFullScreen ? Window.FullScreen : Window.Windowed
    color: Theme.bg
    title: "RT3"

    property string current: "home"
    property string previous: "home"
    property int dark: 0                 // 0 normal, 1 night (dimmed), 2 screen off
    property bool cameraManual: false
    property bool frontDismissed: false

    readonly property bool frontObstacle: !Car.pdcOff && Car.pdcFront.some(d => d >= 0)
    readonly property bool frontAuto: frontObstacle && !frontDismissed && !Car.reverse && !cameraManual
    readonly property bool parkingShown: Car.reverse || cameraManual || frontAuto

    function screenById(id) {
        return ({ home: home, nav: navScreen, audio: audioScreen, phone: phoneScreen, messages: messagesScreen,
                  vehicle: vehicleScreen, settings: settingsScreen, climate: climateScreen, sound: soundScreen })[id]
    }
    readonly property var active: parkingShown ? parking : screenById(current)

    function go(id) {
        if (id !== current) { previous = current; current = id }
    }

    // where the pop-up window goes so that it hides nothing important
    function popupPlacement() {
        if (parkingShown) return parking.pdcOnly ? "right" : "top"
        // on the radio the top right corner is free; the frequency and presets stay visible
        return current === "audio" && Audio.isRadio ? "topright" : "bottom"
    }
    function showPopup(title, value, level) {
        popups.placement = popupPlacement()
        popups.show(title, value, level)
    }

    function handleKey(key, isLong) {
        if (dark === 2) { dark = 0; return }      // any key wakes the screen

        // keys that work everywhere, also on the parking screen
        switch (key) {
        case Rt3.VolUp: case Rt3.VolDown:
            Audio.volume = Math.max(0, Math.min(30, Audio.volume + (key === Rt3.VolUp ? 1 : -1)))
            Audio.muted = false
            showPopup("Сила на звука", String(Audio.volume), Audio.volume / 30)
            return
        case Rt3.VolPress:
            if (parkingShown) {
                parking.beepMuted = !parking.beepMuted
                showPopup("Парктроник", parking.beepMuted ? "сигналът е спрян" : "сигналът е пуснат")
            } else {
                Audio.muted = !Audio.muted
                showPopup("Звук", Audio.muted ? "изключен" : "включен · " + Audio.volume)
            }
            return
        case Rt3.Eject:
            if (!Car.reverse) cameraManual = !cameraManual
            return
        case Rt3.Dark:
            dark = (dark + 1) % 3
            return
        }

        if (parkingShown) {
            if (frontAuto && !Car.reverse && !cameraManual) {
                frontDismissed = true                  // any key hides the automatic front view
                if (key === Rt3.Esc) return
            } else if (cameraManual && key === Rt3.Esc) {
                cameraManual = false
                return
            } else {
                parking.handleKey(key, isLong)
                return
            }
        }

        switch (key) {
        case Rt3.Menu: go("home"); return
        case Rt3.Nav: go("nav"); return
        case Rt3.Audio: go("audio"); return
        case Rt3.Band:
            // BAND opens the radio; on the radio it switches FM1 / FM2 / FM3
            if (current === "audio" && Audio.isRadio) Audio.band = (Audio.band + 1) % Audio.bands.length
            else { Audio.source = 0; Audio.playing = true; audioScreen.listIndex = -1; go("audio") }
            return
        case Rt3.Source:
            Audio.source = (Audio.source + 1) % Audio.sources.length
            audioScreen.listIndex = -1
            if (current !== "audio") showPopup("Източник", Audio.isRadio ? "FM радио · " + Audio.radioLabel() : Audio.sources[Audio.source])
            return
        case Rt3.Prev: case Rt3.Next:
            if (Audio.isRadio) Audio.seek(key === Rt3.Next ? 1 : -1)
            else Audio.setTrack(Audio.track + (key === Rt3.Next ? 1 : -1))
            if (current !== "audio") showPopup(Audio.isRadio ? "Радио" : "Музика", Audio.nowPlaying())
            return
        case Rt3.List:
            if (current !== "audio") { go("audio"); audioScreen.toggleList(); return }
            break
        case Rt3.Tel: case Rt3.Green: go("phone"); return
        case Rt3.Msgs: go("messages"); return
        case Rt3.Clim: go("climate"); popups.hide(); return
        case Rt3.Eq:
            if (current === "sound") soundScreen.nextTab(); else go("sound")
            return
        case Rt3.Trip:
            if (current === "vehicle") vehicleScreen.nextTab(); else go("vehicle")
            return
        case Rt3.Sos:
            showPopup("SOS", "задръжте 3 секунди за 112")
            return
        }

        const screen = screenById(current)
        if (screen.handleKey(key, isLong)) return
        if (key === Rt3.Esc && current !== "home") go("home")
    }

    Connections {
        target: KeyInput
        function onPressed(key) { win.handleKey(key, false) }
        function onLongPressed(key) { win.handleKey(key, true) }
        function onSimulate(action) { Car.simulate(action) }
    }

    Connections {
        target: Car
        function onClimateEvent(field) {
            if (win.current === "climate" && !win.parkingShown) {
                climateScreen.flash(field)
            } else {
                popups.placement = win.popupPlacement()
                popups.showClimate(field)
            }
        }
        function onCarEvent(title, value) { win.showPopup(title, value) }
        function onPdcChanged() { win.frontDismissed = false }
    }

    StatusBar {
        id: statusBar
        width: parent.width
        title: win.active ? win.active.title : ""
        muted: Audio.muted
    }

    Item {
        id: stage
        y: Theme.barHeight
        width: parent.width
        height: parent.height - Theme.barHeight - Theme.hintHeight

        HomeScreen {
            id: home
            anchors.fill: parent
            visible: win.current === "home"
            onOpen: (screenId) => win.go(screenId)
        }
        PlaceholderScreen {
            id: navScreen; anchors.fill: parent; visible: win.current === "nav"
            title: "Навигация"; message: "Android Auto с навигацията от телефона"; stage: "предстои: етап Android Auto"
        }
        AudioScreen {
            id: audioScreen; anchors.fill: parent; visible: win.current === "audio"
            onMessage: (title, value) => win.showPopup(title, value)
        }
        PlaceholderScreen {
            id: phoneScreen; anchors.fill: parent; visible: win.current === "phone"
            title: "Телефон"; message: "Bluetooth хендсфри с оригиналния микрофон"; stage: "предстои: етап Звук и Bluetooth"
        }
        PlaceholderScreen {
            id: messagesScreen; anchors.fill: parent; visible: win.current === "messages"
            title: "Съобщения"; message: "SMS през Bluetooth, четене на глас"; stage: "предстои: етап Звук и Bluetooth"
        }
        SoundScreen { id: soundScreen; anchors.fill: parent; visible: win.current === "sound" }
        VehicleScreen { id: vehicleScreen; anchors.fill: parent; visible: win.current === "vehicle" }
        SettingsScreen { id: settingsScreen; anchors.fill: parent; visible: win.current === "settings" }
        ClimateScreen { id: climateScreen; anchors.fill: parent; visible: win.current === "climate" }

        ParkingOverlay {
            id: parking
            anchors.fill: parent
            visible: win.parkingShown
            manual: win.cameraManual
            forcePdc: win.frontAuto
        }
    }

    HintBar {
        width: parent.width
        anchors.bottom: parent.bottom
        hints: win.active ? win.active.hints : []
    }

    PopupLayer {
        id: popups
        anchors.fill: parent
    }

    Rectangle {
        anchors.fill: parent
        color: "black"
        opacity: win.dark === 1 ? 0.5 : 1
        visible: win.dark > 0
        Text {
            visible: win.dark === 2
            anchors.centerIn: parent
            text: "Екранът е изключен · натиснете бутон"
            color: "#3A4250"; font.family: Theme.font; font.pixelSize: 15
        }
    }
}
