import QtQuick
import QtQuick.Window
import Rt3Ui

// The whole 800 x 480 screen: top bar, current screen, climate bar, and the
// layers above them (key hints for a moment, parking, pop-up window, night
// mode / screen off).
// Global RT3 keys are handled here; the rest go to the current screen.
Window {
    id: win
    // full screen: the screen's size (in logical pixels, so with QT_SCALE_FACTOR a
    // Full HD panel shows the same layout, larger and sharper; the width stretches)
    width: startFullScreen ? Screen.width : Theme.screenWidth
    height: startFullScreen ? Screen.height : Theme.screenHeight
    visible: true
    visibility: startFullScreen ? Window.FullScreen : Window.Windowed
    color: Theme.bg
    title: "RT3"
    Component.onCompleted: { AndroidAuto.night = night; hintBar.flash() }

    property string current: "home"
    property string previous: "home"
    property int dark: 0                 // DARK key: 0 normal, 1 night (dimmed), 2 screen off
    // Night: by the DARK key, or by the display setting (Auto follows the car's lights)
    readonly property int brightnessSetting: settingsScreen.values.brightness
    readonly property bool night: dark === 1 || brightnessSetting === 2 || (brightnessSetting === 0 && Car.lights)
    onNightChanged: AndroidAuto.night = night
    property bool cameraManual: false
    property bool frontDismissed: false

    // for automated checks (selftest check:volume=15)
    readonly property int volume: Audio.volume
    readonly property bool phonePairing: Phone.pairing
    readonly property string aaState: AndroidAuto.state
    readonly property string aaPhone: AndroidAuto.phone
    readonly property string powerState: Power.state
    readonly property bool mediaOff: Audio.mediaOff
    property bool standbyInfo: false     // a key pressed with the ignition off: show the countdown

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

    // the home tiles "radio" and "music" open the audio screen on that kind of source
    property int lastMusicSource: 1
    Connections { target: Audio; function onSourceChanged() { if (!Audio.isRadio) win.lastMusicSource = Audio.source } }
    function openFromHome(id) {
        if (id === "radio") { Audio.source = 0; Audio.playing = true; audioScreen.listIndex = -1; go("audio") }
        else if (id === "music") { if (Audio.isRadio) Audio.source = lastMusicSource; audioScreen.listIndex = -1; go("audio") }
        else go(id)
    }

    // where the pop-up window goes so that it hides nothing important
    function showPopup(title, value, level) {
        popups.show(title, value, level)
    }

    function readLatestMessage() {
        for (const c of Phone.conversations) {
            for (let i = c.messages.length - 1; i >= 0; i--) {
                if (!c.messages[i].me) { Speech.say(c.name + " пише: " + c.messages[i].text); return }
            }
        }
        showPopup("Съобщения", "няма съобщения")
    }

    function handleKey(key, isLong) {
        if (Power.state !== "on") {               // ignition off: keys only show how long it stays up
            standbyInfo = true
            standbyInfoTimer.restart()
            return
        }
        if (dark === 2) { dark = 0; return }      // any key wakes the screen

        // an incoming call takes the green and red keys before anything else
        if (Phone.callState === "incoming") {
            if (key === Rt3.Green || key === Rt3.Ok) { Phone.answer(); return }
            if (key === Rt3.Red || key === Rt3.Esc) { Phone.hangup(); return }
            if (key !== Rt3.VolUp && key !== Rt3.VolDown && key !== Rt3.VolPress) return
        }
        if (key === Rt3.Red) {
            if (Phone.callState !== "") Phone.hangup()
            return
        }

        // keys that work everywhere, also on the parking screen
        switch (key) {
        case Rt3.VolUp: case Rt3.VolDown:
            Audio.volume = Math.max(0, Math.min(30, Audio.volume + (key === Rt3.VolUp ? 1 : -1)))
            Audio.muted = false
            showPopup("Сила на звука", String(Audio.volume), Audio.volume / 30)
            return
        case Rt3.VolPress:
            if (isLong) {                             // hold: media off / on
                Audio.setMediaOff(!Audio.mediaOff)
                // media off: the system stays as the car's monitor
                if (Audio.mediaOff && !parkingShown) go("vehicle")
                showPopup("Медия", Audio.mediaOff ? "изключена · остава наблюдението на колата" : "включена")
            } else if (parkingShown) {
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
        case Rt3.Nav: case Rt3.Audio: case Rt3.Band: case Rt3.Source: case Rt3.Prev: case Rt3.Next:
            if (Audio.mediaOff) {                     // media is off: say how to bring it back
                showPopup("Медията е изключена", "задръжте копчето VOL, за да я включите")
                return
            }
            break
        }

        switch (key) {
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
            if (key === Rt3.Next) Audio.next(); else Audio.previous()
            if (current !== "audio") showPopup(Audio.isRadio ? "Радио" : "Музика", Audio.nowPlaying())
            return
        case Rt3.List:
            // screens with their own list (phone, audio) use LIST; elsewhere it opens the audio list
            if (screenById(current).handleKey(key, isLong)) return
            go("audio"); audioScreen.toggleList()
            return
        case Rt3.Tel: go("phone"); return
        case Rt3.Green:
            if (current === "phone") phoneScreen.handleKey(key, isLong)
            else if (current === "messages") messagesScreen.handleKey(key, isLong)
            else go("phone")
            return
        case Rt3.Ta:
            if (current === "messages") messagesScreen.readAloud(); else readLatestMessage()
            return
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

        // NAV and AUDIO screens are covered while the media is off; ESC/MENU still leave them
        if (mediaCover.visible && key !== Rt3.Esc) return
        const screen = screenById(current)
        if (screen.handleKey(key, isLong)) return
        if (key === Rt3.Esc && current !== "home") go("home")
    }

    Connections {
        target: KeyInput
        function onPressed(key) { win.handleKey(key, false) }
        function onLongPressed(key) { win.handleKey(key, true) }
        function onSimulate(action) {
            if (action.startsWith("phone:")) Phone.simulate(action.slice(6))
            else Car.simulate(action)
        }
    }

    Connections {
        target: Car
        function onClimateEvent(field) {
            // recirculation, rear window and AUTO are not in the climate picture
            const c = Car.climate
            const flag = ({ recirc: ["Въздух", ({ auto: "автоматично", recirc: "рециркулация", fresh: "външен" })[c.air]],
                            rear: ["Задно стъкло", c.rearDefrost ? "включено" : "изключено"],
                            auto: ["Климатик", "AUTO"] })[field]
            if (flag) {
                win.showPopup(flag[0], flag[1])
            } else if (win.current === "climate" && !win.parkingShown) {
                climateScreen.flash(field)
            } else {
                popups.showClimate(field)
            }
        }
        function onCarEvent(title, value) { win.showPopup(title, value) }
        // the trip computer button on the wiper stalk: short = next trip, long = reset the one shown
        function onTripButton(isLong) {
            if (isLong) {
                if (popups.mode === "trip") Car.resetTrip(popups.trip)
                else if (win.current === "vehicle" && vehicleScreen.tab === 1) Car.resetTrip(vehicleScreen.trip)
            } else if (win.current === "vehicle" && vehicleScreen.tab === 1 && !win.parkingShown) {
                vehicleScreen.trip = vehicleScreen.trip === 1 ? 2 : 1
            } else {
                popups.nextTrip()
            }
        }
        function onPdcChanged() { win.frontDismissed = false }
    }

    Connections {
        target: Phone
        function onNotify(title, value) { win.showPopup(title, value) }
        function onMessageReceived(name, text) {
            // while driving the text is not shown; it is read aloud if that is switched on
            win.showPopup("Ново съобщение от " + name, Car.driving ? "натиснете TA/PTY, за да го чуете" : text)
            if (Car.driving && settingsScreen.values.readAloud) Speech.say(name + " пише: " + text)
        }
    }

    Backdrop { anchors.fill: parent }

    StatusBar {
        id: statusBar
        width: parent.width
        title: win.active ? win.active.title : ""
        muted: Audio.muted
        mediaOff: Audio.mediaOff
        home: win.current === "home" && !win.parkingShown
        logo: brandLogo
    }

    Item {
        id: stage
        y: Theme.barHeight
        width: parent.width
        height: parent.height - Theme.barHeight - Theme.hintHeight

        HomeScreen {
            id: home
            objectName: "home"
            anchors.fill: parent
            visible: win.current === "home"
            onOpen: (screenId) => win.openFromHome(screenId)
        }
        AndroidAutoScreen {
            id: navScreen; anchors.fill: parent; visible: win.current === "nav"
        }
        AudioScreen {
            id: audioScreen; anchors.fill: parent; visible: win.current === "audio"
            onMessage: (title, value) => win.showPopup(title, value)
        }
        PhoneScreen { id: phoneScreen; objectName: "phoneScreen"; anchors.fill: parent; visible: win.current === "phone" }
        MessagesScreen { id: messagesScreen; anchors.fill: parent; visible: win.current === "messages" }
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

    ClimateBar {
        id: climateBar
        width: parent.width
        anchors.bottom: parent.bottom
        climateOpen: win.current === "climate"
    }

    // which keys work here: shown for a few seconds when a screen opens
    HintBar {
        id: hintBar
        objectName: "hintBar"
        width: parent.width
        anchors.bottom: climateBar.top
        hints: win.active ? win.active.hints : []
        opacity: shown ? 1 : 0
        visible: opacity > 0
        property bool shown: false
        Behavior on opacity { NumberAnimation { duration: 300 } }
        Timer { id: hintTimer; interval: 5000; onTriggered: hintBar.shown = false }
        function flash() { shown = true; hintTimer.restart() }
    }
    onActiveChanged: hintBar.flash()

    // the media screens while the media is off
    Rectangle {
        id: mediaCover
        objectName: "mediaCover"
        visible: Audio.mediaOff && (win.current === "nav" || win.current === "audio") && !win.parkingShown
        x: 0; y: Theme.barHeight
        width: parent.width; height: parent.height - Theme.barHeight - Theme.hintHeight
        color: Theme.bg
        Column {
            anchors.centerIn: parent
            spacing: 10
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Медията е изключена"
                color: Theme.fg; font.family: Theme.font; font.pixelSize: 26; font.bold: true
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Радиото, музиката и Android Auto са спрени. Остават функциите на колата и обажданията."
                color: Theme.sub; font.family: Theme.font; font.pixelSize: 15
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Задръжте копчето VOL, за да я включите"
                color: Theme.accent; font.family: Theme.font; font.pixelSize: 15; font.weight: Font.DemiBold
            }
        }
    }

    PopupLayer {
        id: popups
        anchors.fill: parent
    }

    CallOverlay {
        anchors.fill: parent
    }

    Rectangle {
        anchors.fill: parent
        color: "black"
        opacity: win.dark === 2 ? 1 : 0.45
        visible: win.dark === 2 || win.night
        Text {
            visible: win.dark === 2
            anchors.centerIn: parent
            text: "Екранът е изключен · натиснете бутон"
            color: "#3A4250"; font.family: Theme.font; font.pixelSize: 15
        }
    }

    // Ignition off: dark screen, no sound; a key shows the countdown for a moment.
    Rectangle {
        objectName: "standby"
        anchors.fill: parent
        color: "black"
        visible: Power.state !== "on"
        Column {
            anchors.centerIn: parent
            spacing: 8
            visible: win.standbyInfo || Power.state === "shutdown"
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: Power.state === "shutdown" ? "Изключване…" : "Запалването е изключено"
                color: Theme.sub; font.family: Theme.font; font.pixelSize: 20; font.weight: Font.DemiBold
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: Power.state === "standby"
                text: "Системата се изключва след " + Math.floor(Power.remaining / 60) + ":" + String(Power.remaining % 60).padStart(2, "0")
                      + " · при запалване тръгва веднага"
                color: "#5A6270"; font.family: Theme.font; font.pixelSize: 15
            }
        }
    }
    Timer { id: standbyInfoTimer; interval: 8000; onTriggered: win.standbyInfo = false }
    Connections {
        target: Power
        function onChanged() {
            if (Power.state === "on") {
                win.standbyInfo = false
                splash.play()           // the ignition is back: the start-up animation
            }
        }
    }

    // Start-up picture (--splash): takes over from the boot theme unseen, then fades out
    Splash {
        id: splash
        objectName: "splash"
        anchors.fill: parent
        image: splashImage
        dir: splashDir
        spec: splashSpec
    }
}
