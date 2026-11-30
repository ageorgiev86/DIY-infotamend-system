pragma Singleton
import QtQuick

// Colours and sizes shared by every screen. Same palette as the HTML simulator.
QtObject {
    readonly property int screenWidth: 800
    readonly property int screenHeight: 480
    readonly property int barHeight: 44
    readonly property int hintHeight: 36

    readonly property color bg: "#0B0E13"
    readonly property color bar: "#07090D"
    readonly property color barLine: "#161B24"
    readonly property color card: "#141922"
    readonly property color cardLine: "#1E2530"
    readonly property color raised: "#1A202A"
    readonly property color focusBg: "#16283A"
    readonly property color track: "#252E3B"

    readonly property color fg: "#E8ECF2"
    readonly property color sub: "#AEB7C4"
    readonly property color muted: "#8B95A5"
    readonly property color accent: "#4FB8FF"
    readonly property color ok: "#3DD68C"
    readonly property color warn: "#FFB86B"
    readonly property color bad: "#FF5A5F"

    // Inter if installed (Debian package fonts-inter), otherwise Qt picks a fallback.
    readonly property string font: "Inter"

    function temp(t) { return t.toFixed(1).replace(".", ",") + " °C" }
    function metres(d) { return d.toFixed(2).replace(".", ",") + " м" }
    function pdcColor(d) { return d < 0 ? muted : d < 0.4 ? bad : d < 0.8 ? "#FF9F43" : "#FFD166" }
}
