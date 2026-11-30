pragma Singleton
import QtQuick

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
    property bool playing: true

    // ---- FM radio ----
    readonly property var bands: ["FM1", "FM2", "FM3"]
    // example stations for testing (names are placeholders, not real broadcasters)
    readonly property var stations: [
        { f: 88.0, n: "CLASSIC" }, { f: 89.5, n: "JAZZ" }, { f: 91.4, n: "CITY" }, { f: 94.9, n: "ROCK" },
        { f: 96.2, n: "NEWS FM" }, { f: 99.0, n: "POP" }, { f: 101.6, n: "RETRO" }, { f: 103.8, n: "TALK" },
        { f: 106.3, n: "DANCE" }
    ]
    property int band: 0
    property real freq: 96.2
    property var presets: [
        [96.2, 88.0, 94.9, 99.0, 101.6, 103.8],
        [89.5, 91.4, 106.3, -1, -1, -1],
        [-1, -1, -1, -1, -1, -1]
    ]

    function fmtFreq(f) { return f.toFixed(1).replace(".", ",") }
    function stationName(f) {
        for (const s of stations) if (Math.abs(s.f - f) < 0.05) return s.n
        return ""
    }
    function radioLabel() {
        const n = stationName(freq)
        return fmtFreq(freq) + " MHz" + (n ? " · " + n : "")
    }
    function tune(f) { freq = Math.round(Math.max(87.5, Math.min(108, f)) * 10) / 10 }
    function seek(dir) {
        let next = null
        if (dir > 0) {
            for (const s of stations) if (s.f > freq + 0.05) { next = s; break }
            if (!next) next = stations[0]
        } else {
            for (let i = stations.length - 1; i >= 0; i--) if (stations[i].f < freq - 0.05) { next = stations[i]; break }
            if (!next) next = stations[stations.length - 1]
        }
        freq = next.f
        playing = true
    }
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
    function nowPlaying() { return isRadio ? radioLabel() : tracks[track].t }

    property Timer ticker: Timer {
        interval: 1000; repeat: true
        running: audio.playing && !audio.isRadio
        onTriggered: {
            audio.position += 1
            if (audio.position >= audio.tracks[audio.track].len) audio.setTrack(audio.track + 1)
        }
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

    function setBand(i, db) {
        const copy = eq.slice()
        copy[i] = Math.max(-12, Math.min(12, db))
        eq = copy
        eqPreset = "Потребителски"
    }
    function applyPreset(i) { eq = eqPresets[i].v.slice(); eqPreset = eqPresets[i].n }
}
