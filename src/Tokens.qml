import QtQuick

// Lumen's design tokens (docs/design.md §3). Three looks share one formula:
// "eclipse" (the default), black glass lit at the rim like the logo, with
// progress drawn in the logo's prism; "lumen", graphite glass with warm ink
// and a lamplight gold; and "omarchy", which follows the desktop theme live. Every view
// takes its colors, sizes and motion from here through the `ui` id that
// Main.qml gives this object; nothing invents its own numbers.
QtObject {
    id: tokens

    // ── Preferences, followed live ───────────────────────────────────────
    function pref(key, fallback) {
        return typeof settings.value === "function" ? settings.value(key, fallback) : fallback
    }
    property string look: pref("look", "eclipse")
    // "auto" follows the desktop's light or dark; "dark" and "light" pin it.
    property string mode: pref("lumen.mode", "auto")
    // The window is translucent and Hyprland blurs the desktop behind it.
    property bool glassWindow: pref("glass", true)
    property Connections watcher: Connections {
        target: settings
        ignoreUnknownSignals: true
        function onChanged(key) {
            if (key === "look") tokens.look = tokens.pref("look", "eclipse")
            else if (key === "lumen.mode") tokens.mode = tokens.pref("lumen.mode", "auto")
            else if (key === "glass") tokens.glassWindow = tokens.pref("glass", true)
        }
    }
    readonly property bool omarchy: look === "omarchy"
    readonly property bool eclipse: look !== "omarchy" && look !== "lumen"
    readonly property bool light: omarchy ? theme.light : (mode === "auto" ? theme.light : mode === "light")

    // ── The three base colors every other color is derived from ──────────
    // Lumen dark: graphite with a breath of indigo, warm paper-white ink and
    // a soft lamplight gold, the one color that ever stands out.
    // Eclipse: near-black with a cool cast, moonlit ink, and the ember of the
    // logo's lower rim; its light half is a cool paper.
    readonly property color base: omarchy ? theme.background
        : eclipse ? (light ? "#f3f3f6" : "#07070a") : (light ? "#f5f3ee" : "#111217")
    readonly property color fg: omarchy ? theme.foreground
        : eclipse ? (light ? "#121217" : "#eceef4") : (light ? "#1c1b19" : "#ebe8e2")
    readonly property color accent: omarchy ? theme.accent
        : eclipse ? (light ? "#e0592a" : "#ff8a4a") : (light ? "#b5761c" : "#f2c46d")

    // The prism the logo's rim is lit with, for progress and level fills:
    // blue, lavender, pink, ember. Other looks fill in their accent alone.
    readonly property color prism0: eclipse ? "#2f6bff" : accent
    readonly property color prism1: eclipse ? "#8fb4ff" : accent
    readonly property color prism2: eclipse ? "#f3b7f0" : accent
    readonly property color prism3: eclipse ? "#ff8a4a" : accent
    // A rim of light: the prism's soft glow under a filled track.
    readonly property color prismGlow: eclipse ? Qt.rgba(1, 0.54, 0.29, light ? 0.0 : 0.35) : "transparent"

    // ink(a): the foreground at alpha a. Every grey is one of these.
    function ink(a) { return Qt.rgba(fg.r, fg.g, fg.b, a) }
    function mix(a, b, t) {
        return Qt.rgba(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, 1)
    }
    function alpha(c, a) { return Qt.rgba(c.r, c.g, c.b, a) }
    function named(key, fallback) {
        const c = omarchy ? theme.colors[key] : undefined
        return c !== undefined ? c : fallback
    }
    function luminance(c) { return 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b }

    // Color (§3.1)
    readonly property color bg: base
    readonly property color bgVideo: "#000000"
    // How opaque the glass is: enough that muted text keeps its contrast
    // over a busy wallpaper, little enough that the blur reads as glass.
    readonly property real glassAlpha: light ? 0.94 : (eclipse ? 0.92 : 0.90)
    // The window itself, behind everything but video.
    readonly property color shell: glassWindow ? alpha(base, glassAlpha) : base
    // The side panel: a touch lifted from the shell, still glass.
    readonly property color panel: glassWindow ? alpha(mix(base, fg, 0.035), Math.min(1, glassAlpha + 0.03)) : mix(base, fg, 0.035)
    readonly property color surface: mix(base, fg, 0.04)
    readonly property color surfaceRaised: mix(base, fg, light ? 0.03 : 0.07)
    readonly property color glass: alpha(mix(base, fg, light ? 0.02 : 0.06), light ? 0.90 : 0.80)
    readonly property color hairline: ink(0.06)
    readonly property color border: ink(light ? 0.12 : 0.10)
    readonly property color text: fg
    readonly property color textMuted: ink(0.62)
    readonly property color icon: ink(0.55)
    readonly property color textDisabled: ink(0.30)
    readonly property color fillRest: ink(0.07)
    readonly property color fillHover: ink(0.12)
    readonly property color fillPressed: ink(0.18)
    readonly property color stripe: ink(0.03)
    // Buttons carry the look's color: a plate tinted with the accent and
    // edged in it, and a primary that is filled outright (Eclipse fills it
    // with the logo's prism, blue through violet to ember).
    readonly property color buttonRest: alpha(accent, light ? 0.12 : 0.11)
    readonly property color buttonHover: alpha(accent, light ? 0.19 : 0.18)
    readonly property color buttonPressed: alpha(accent, light ? 0.27 : 0.26)
    readonly property color buttonBorder: alpha(accent, light ? 0.30 : 0.24)
    readonly property color buttonInk: light ? mix(accent, fg, 0.45) : mix(accent, fg, 0.55)
    readonly property color primaryStart: eclipse ? prism0 : accent
    readonly property color primaryMid: eclipse ? "#9a63f0" : accent
    readonly property color primaryEnd: eclipse ? prism3 : accent
    readonly property color onPrimary: eclipse ? "#ffffff" : onAccent
    readonly property color onAccent: omarchy ? theme.accentForeground : (luminance(accent) > 0.5 ? "#16130d" : "#ffffff")
    readonly property color selection: omarchy ? named("selection", mix(base, accent, 0.25)) : (eclipse ? alpha(prism1, light ? 0.20 : 0.13) : alpha(accent, light ? 0.16 : 0.14))
    readonly property color seekBuffered: ink(0.28)
    readonly property color danger: named("red", light ? "#c4472f" : "#ec7a62")
    readonly property color success: named("green", light ? "#4d8a45" : "#93cf8c")
    // Section labels stay quiet in Lumen's look; Omarchy's apps tint them blue.
    readonly property color sectionLabel: omarchy ? named("blue", accent) : ink(0.45)
    readonly property color scrim: Qt.rgba(0, 0, 0, light ? 0.12 : 0.35)
    readonly property color shadow: Qt.rgba(0, 0, 0, light ? 0.14 : 0.35)

    // Radius (§3.2)
    // Omarchy's look rounds as its apps do; the others are softly rounded,
    // Eclipse a little more, like the squircle of its logo.
    readonly property int radius: omarchy ? Math.min(theme.radius, 4) : (eclipse ? 8 : 6)
    readonly property int radiusThumb: omarchy ? Math.min(theme.radius, 2) : 4

    // Spacing (§3.3)
    readonly property int s1: 2
    readonly property int s2: 4
    readonly property int s3: 6
    readonly property int s4: 8
    readonly property int s5: 12
    readonly property int s6: 16
    readonly property int s7: 24
    readonly property int s8: 32

    // Type (§3.4): IBM Plex Sans for the interface and Lilex for code and
    // key caps, the pair Monodrive (and Zed) ship on Linux; both are compiled
    // into the binary. Omarchy's look uses the desktop's monospace instead.
    readonly property string font: omarchy ? monoFamily : uiFamily
    readonly property string mono: omarchy ? monoFamily : codeFamily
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
