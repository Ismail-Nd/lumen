import QtQuick

// Lives with the window. Closing the tab must not cancel a pending filter
// change, and a saved equalizer must work without opening the drawer.
QtObject {
    id: eq
    readonly property var frequencies: [31, 62, 125, 250, 500, 1000, 2000, 4000, 8000, 16000]
    property var bands: []
    property real preamp: 0
    property string preset: "flat"
    property bool enabled: false
    property bool applied: false

    function read(key, fallback) {
        return typeof settings.value === "function" ? settings.value("eq." + key, fallback) : fallback
    }

    function clamp(db) {
        return Math.max(-12, Math.min(12, Number(db) || 0))
    }

    Component.onCompleted: {
        const saved = read("bands", []) || []
        bands = frequencies.map((_, i) => clamp(saved[i]))
        preamp = clamp(read("preamp", 0))
        preset = read("preset", "flat")
        enabled = read("enabled", preamp !== 0 || bands.some(db => db !== 0))
    }

    function update(values, gain, key, on) {
        bands = values
        preamp = gain
        preset = key
        enabled = on
        if (typeof settings.setValue === "function") {
            settings.setValue("eq.bands", bands)
            settings.setValue("eq.preamp", preamp)
            settings.setValue("eq.preset", preset)
            settings.setValue("eq.enabled", enabled)
        }
        debounce.restart()
    }

    function apply() {
        if (!player.hasMedia)
            return
        if (applied)
            player.command(["af", "remove", "@eq"])
        applied = enabled
        if (enabled) {
            const filters = frequencies.map((hz, i) => "equalizer=f=" + hz + ":t=o:w=1:g=" + bands[i])
            filters.push("volume=" + preamp + "dB")
            player.command(["af", "add", "@eq:lavfi=[" + filters.join(",") + "]"])
        }
    }

    readonly property Timer debounce: Timer {
        interval: 80
        onTriggered: eq.apply()
    }
    readonly property Connections playback: Connections {
        target: player
        function onFileLoaded() {
            eq.debounce.stop()
            eq.apply()
        }
    }
}
