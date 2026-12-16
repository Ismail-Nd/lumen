import QtQuick

// Lumen's design tokens (docs/design.md §3), derived live from the Omarchy
// theme. Every view takes its colors, sizes and motion from here through the
// `ui` id that Main.qml gives this object; nothing invents its own numbers.
QtObject {
    // ink(a): the theme's foreground at alpha a. Every grey is one of these.
    function ink(a) { return Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, a) }
    function mix(a, b, t) {
        return Qt.rgba(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, 1)
    }
    function alpha(c, a) { return Qt.rgba(c.r, c.g, c.b, a) }
    function named(key, fallback) {
        const c = theme.colors[key]
        return c !== undefined ? c : fallback
    }

    // Color (§3.1)
    readonly property color bg: theme.background
    readonly property color bgVideo: "#000000"
    readonly property color surface: mix(theme.background, theme.foreground, 0.04)
    readonly property color surfaceRaised: mix(theme.background, theme.foreground, 0.07)
    readonly property color glass: alpha(surfaceRaised, theme.light ? 0.92 : 0.84)
    readonly property color hairline: ink(0.06)
    readonly property color border: ink(0.12)
    readonly property color text: theme.foreground
    readonly property color textMuted: ink(0.65)
    readonly property color icon: ink(0.55)
    readonly property color textDisabled: ink(0.30)
    readonly property color fillRest: ink(0.08)
    readonly property color fillHover: ink(0.14)
    readonly property color fillPressed: ink(0.20)
    readonly property color stripe: ink(0.03)
    readonly property color accent: theme.accent
    readonly property color onAccent: theme.accentForeground
    readonly property color selection: named("selection", mix(theme.background, theme.accent, 0.25))
    readonly property color seekBuffered: ink(0.30)
    readonly property color danger: named("red", "#e06c75")
    readonly property color success: named("green", "#98c379")
    readonly property color sectionLabel: named("blue", theme.accent)
    readonly property color scrim: Qt.rgba(0, 0, 0, theme.light ? 0.15 : 0.30)
    readonly property color shadow: Qt.rgba(0, 0, 0, 0.25)

    // Radius (§3.2)
    readonly property int radius: Math.min(theme.radius, 4)
    readonly property int radiusThumb: Math.min(theme.radius, 2)

    // Spacing (§3.3)
    readonly property int s1: 2
    readonly property int s2: 4
    readonly property int s3: 6
    readonly property int s4: 8
    readonly property int s5: 12
    readonly property int s6: 16
    readonly property int s7: 24
    readonly property int s8: 32

    // Type (§3.4). The whole UI is set in the desktop's monospace, as
    // Monodrive does on Omarchy.
    readonly property string font: monoFamily
    readonly property int caption: 11
    readonly property int small: 12
    readonly property int body: 13
    readonly property int title: 14
    readonly property int display: 22

    // Sizes (§3.5)
    readonly property int rowCompact: 24
    readonly property int row: 28
    readonly property int rowTall: 40
    readonly property int barHeight: 40
    readonly property int controlBarHeight: 56
    readonly property int iconButton: 28
    readonly property int iconSize: 16
    readonly property int field: 28
    readonly property int sidePanel: 320
    readonly property int palette: 560
    readonly property int toastHeight: 32

    // Motion (§5)
    readonly property int enter: 200
    readonly property int exit: 150
    readonly property int chromeHide: 300
    readonly property int rise: 8
    readonly property var easeOut: [0.22, 1, 0.36, 1, 1, 1]

    // Formats seconds as h:mm:ss or m:ss.
    function time(seconds) {
        if (!isFinite(seconds) || seconds < 0)
            seconds = 0
        const s = Math.floor(seconds % 60), m = Math.floor(seconds / 60) % 60, h = Math.floor(seconds / 3600)
        const ss = s < 10 ? "0" + s : "" + s
        if (h > 0)
            return h + ":" + (m < 10 ? "0" + m : m) + ":" + ss
        return m + ":" + ss
    }
}
