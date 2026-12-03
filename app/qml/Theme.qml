pragma Singleton
import QtQuick

// Colours and sizes shared by every screen: dark navy with glowing blue, as the
// design picture (docs/design.md). Same palette as the HTML simulator.
QtObject {
    readonly property int screenWidth: 800
    readonly property int screenHeight: 480
    readonly property int barHeight: 50          // top bar: clock, logo, date
    readonly property int hintHeight: 54         // bottom bar: climate strip

    readonly property color bg: "#040A16"
    readonly property color bar: "#030712"
    readonly property color barLine: "#123A6E"
    readonly property color card: "#0A1A33"
    readonly property color cardTop: "#0E2342"   // cards are a soft gradient from this to card
    readonly property color cardLine: "#16345F"
    readonly property color raised: "#10264A"
    readonly property color focusBg: "#0F3A78"
    readonly property color focusTop: "#1E5FB8"
    readonly property color track: "#14294A"

    readonly property color fg: "#EAF3FF"
    readonly property color sub: "#9FB6D6"
    readonly property color muted: "#6E86A8"
    readonly property color accent: "#3AA4FF"
    readonly property color glow: "#2F8CFF"
    readonly property color ok: "#3DD68C"
    readonly property color warn: "#FFB86B"
    readonly property color bad: "#FF5A5F"

    // Inter if installed (Debian package fonts-inter), otherwise Qt picks a fallback.
    readonly property string font: "Inter"

    function temp(t) { return t.toFixed(1).replace(".", ",") + " °C" }
    function metres(d) { return d.toFixed(2).replace(".", ",") + " м" }
    function pdcColor(d) { return d < 0 ? muted : d < 0.4 ? bad : d < 0.8 ? "#FF9F43" : "#5CBF60" }
}
