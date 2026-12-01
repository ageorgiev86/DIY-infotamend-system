pragma Singleton
import QtQuick
import Rt3Ui

// Audio state shared by the screens: volume, source, FM radio, music player,
// equalizer, balance and loudness. Example data for now. Later the FM tuner,
// Bluetooth and CamillaDSP backends will read and set these values.
QtObject {
    id: audio

    // ---- volume ----
    property int volume: 12
    property bool muted: false

    // ---- source ----
    readonly property var sources: ["FM радио", "Bluetooth · Моят телефон", "USB", "Android Auto"]
    property int source: 1
    readonly property bool isRadio: source === 0
    readonly property bool isBluetooth: source === 1
    // music from the phone over Bluetooth (AVRCP) when a phone plays something
    readonly property bool btReady: isBluetooth && Phone.connected && Phone.media.available
    property bool playing: true

    function sourceLabel(i) {
        if (i === 1) return "Bluetooth · " + (Phone.connected ? Phone.deviceName : "няма телефон")
        return sources[i]
    }

    // ---- FM radio (the tuner itself is Radio: TEF6686 or simulated) ----
    readonly property var bands: ["FM1", "FM2", "FM3"]
    readonly property var stations: Radio.stations      // found by the band scan, names from RDS
    property int band: 0
    readonly property real freq: Radio.freq
    // the tuner's audio is on only while the radio is the source and not paused
    readonly property bool radioAudio: isRadio && playing && !mediaOff

    // ---- media off (hold the VOL knob) ----
    // Radio, music and Android Auto stop; calls, parking sensors, climate and
    // the car's screens stay. Holding again brings back what was playing.
    property bool mediaOff: false
    property bool wasPlaying: false
    property bool phoneWasPlaying: false
    function setMediaOff(off) {
        if (off === mediaOff) return
        if (off) {
            wasPlaying = playing
            phoneWasPlaying = btReady && Phone.media.playing
            playing = false
            if (phoneWasPlaying) Phone.mediaPause()
        } else {
            playing = wasPlaying
            if (phoneWasPlaying) Phone.mediaPlay()
        }
        mediaOff = off
        AndroidAuto.mediaOff = off
    }
    onRadioAudioChanged: Radio.audioOn = radioAudio
    property var presets: [
        [96.2, 88.0, 94.9, 99.0, 101.6, 103.8],
        [89.5, 91.4, 106.3, -1, -1, -1],
        [-1, -1, -1, -1, -1, -1]
    ]

    function fmtFreq(f) { return f.toFixed(1).replace(".", ",") }
    function stationName(f) {
        Radio.ps; Radio.stations        // re-evaluate bindings when the name arrives
        return Radio.stationName(f)
    }
    function radioLabel() {
        const n = stationName(freq)
        return fmtFreq(freq) + " MHz" + (n ? " · " + n : "")
    }
    function tune(f) { Radio.tune(Math.max(87.5, Math.min(108, f))) }
    function seek(dir) {
        Radio.seek(dir)
        playing = true
    }
    function scanStations() { Radio.scan(); playing = true }
    function savePreset(i) {
        const copy = presets.map(b => b.slice())
        copy[band][i] = freq
        presets = copy
    }
    function stationIndex() {
        for (let i = 0; i < stations.length; i++) if (Math.abs(stations[i].f - freq) < 0.05) return i
        return 0
    }

    // ---- music player ----
    readonly property var tracks: [
        { t: "Утринна магистрала", a: "Изпълнител 1", len: 221 },
        { t: "Нощен град", a: "Изпълнител 2", len: 198 },
        { t: "По крайбрежието", a: "Изпълнител 3", len: 246 },
        { t: "Стара пътека", a: "Изпълнител 1", len: 187 },
        { t: "Синя линия", a: "Изпълнител 4", len: 233 }
    ]
    property int track: 0
    property int position: 84

    function setTrack(i) { track = (i + tracks.length) % tracks.length; position = 0 }
    function mmss(s) { return Math.floor(s / 60) + ":" + String(s % 60).padStart(2, "0") }
    function nowPlaying() { return isRadio ? radioLabel() : musicTitle }

    // What the music view shows: the phone's player over Bluetooth, or the local example tracks.
    property int tick: 0                 // moves the Bluetooth position on between phone updates
    readonly property string musicTitle: btReady ? (Phone.media.title || "Без име")
        : isBluetooth ? (Phone.connected ? "Пуснете музика на телефона" : "Няма свързан телефон")
        : tracks[track].t
    readonly property string musicArtist: btReady ? Phone.media.artist : isBluetooth ? "" : tracks[track].a
    readonly property int musicDuration: btReady ? Math.round(Phone.media.duration / 1000) : isBluetooth ? 0 : tracks[track].len
    readonly property int musicPosition: btReady ? (tick, Math.round(Phone.media.position / 1000)) : isBluetooth ? 0 : position
    readonly property bool musicPlaying: btReady ? Phone.media.playing : playing

    function next() {
        if (isRadio) seek(1)
        else if (btReady) Phone.mediaNext()
        else if (!isBluetooth) setTrack(track + 1)
    }
    function previous() {
        if (isRadio) seek(-1)
        else if (btReady) Phone.mediaPrevious()
        else if (!isBluetooth) setTrack(track - 1)
    }
    function togglePlay() {
        if (btReady) { if (Phone.media.playing) Phone.mediaPause(); else Phone.mediaPlay() }
        else playing = !playing
    }

    property Timer ticker: Timer {
        interval: 1000; repeat: true
        running: audio.playing && !audio.isRadio && !audio.isBluetooth
        onTriggered: {
            audio.position += 1
            if (audio.position >= audio.tracks[audio.track].len) audio.setTrack(audio.track + 1)
        }
    }
    property Timer btTicker: Timer {
        interval: 1000; repeat: true
        running: audio.btReady && Phone.media.playing
        onTriggered: audio.tick++
    }

    // ---- equalizer, balance, loudness (CamillaDSP settings) ----
    readonly property var eqFreqs: ["31", "63", "125", "250", "500", "1k", "2k", "4k", "8k", "16k"]
    readonly property var eqPresets: [
        { n: "Равен", v: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0] },
        { n: "Бас", v: [6, 5, 4, 2, 0, 0, 0, 0, 0, 0] },
        { n: "Глас", v: [-2, -1, 0, 2, 4, 4, 3, 1, 0, -1] },
        { n: "Рок", v: [4, 3, 1, 0, -1, -1, 1, 3, 4, 4] },
        { n: "Класика", v: [3, 2, 1, 0, 0, 0, 0, 1, 2, 3] }
    ]
    property var eq: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0]   // dB per band, -12..12
    property string eqPreset: "Равен"
    property int balance: 0                            // -9 left .. 9 right
    property int fader: 0                              // -9 rear .. 9 front
    property bool loudness: true
    property int loudnessLevel: 1                      // 0 low, 1 medium, 2 high
    property int speedVolume: 1                        // 0 off, 1 low, 2 medium, 3 high

    // ---- to CamillaDSP ----
    function pushSound() {
        Dsp.setSound({ eq: eq, balance: balance, fader: fader, loudness: loudness, loudnessLevel: loudnessLevel })
    }
    // no sound while the ignition is off
    function pushVolume() { Dsp.setVolume(volume, muted || Power.state !== "on") }
    property Connections power: Connections { target: Power; function onChanged() { audio.pushVolume() } }
    function pushSpeed() { Dsp.setSpeed(Car.vehicle.speed, speedVolume) }
    onEqChanged: pushSound()
    onBalanceChanged: pushSound()
    onFaderChanged: pushSound()
    onLoudnessChanged: pushSound()
    onLoudnessLevelChanged: pushSound()
    onVolumeChanged: pushVolume()
    onMutedChanged: pushVolume()
    onSpeedVolumeChanged: pushSpeed()
    property Connections carSpeed: Connections {
        target: Car
        function onVehicleChanged() { audio.pushSpeed() }
    }
    Component.onCompleted: { pushSound(); pushVolume(); pushSpeed(); Radio.audioOn = radioAudio }

    function setBand(i, db) {
        const copy = eq.slice()
        copy[i] = Math.max(-12, Math.min(12, db))
        eq = copy
        eqPreset = "Потребителски"
    }
    function applyPreset(i) { eq = eqPresets[i].v.slice(); eqPreset = eqPresets[i].n }
}
