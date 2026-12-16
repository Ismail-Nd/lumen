import QtQuick
import QtQuick.Controls

// The sleep timer (KMPlayer's "sleep / shut down after"): after N minutes,
// at the end of this file or at the end of the playlist, fade the volume out
// over the last 30 s, pause, and then optionally quit or suspend. Its timer
// only runs while armed, and wakes about once a minute until the fade.
Item {
    id: sleep
    visible: false

    // "off" | "minutes" | "file" | "playlist"
    property string mode: "off"
    property real minutes: 0
    // What happens once playback is paused: "pause" | "quit" | "suspend".
    property string thenAction: String(preference("sleep.then", "pause"))
    readonly property bool armed: mode !== "off"
    // Seconds left as of the last tick; −1 while it can't be known yet (no
    // media, or the playlist isn't on its last file).
    property real remaining: -1
    readonly property bool fading: savedVolume >= 0
    readonly property int fadeSeconds: 30
    // The volume before the fade began, restored afterwards; −1 when not fading.
    property real savedVolume: -1
    property real deadline: 0

    // The menu's choices: [value, label]. A value is 0 (off), minutes, "file" or "playlist".
    readonly property var presets: [15, 30, 45, 60, 90, 120]
    readonly property var choices: [[0, qsTr("Off")]]
        .concat(presets.map(m => [m, qsTr("%1 minutes").arg(m)]))
        .concat([["file", qsTr("End of this file")], ["playlist", qsTr("End of playlist")]])
    readonly property var current: mode === "off" ? 0 : mode === "minutes" ? minutes : mode
    readonly property var thenChoices: [["pause", qsTr("Then pause")], ["quit", qsTr("Then quit Lumen")],
                                        ["suspend", qsTr("Then suspend the computer")]]
    // Short text for the control bar: "28m", "20s", or "" while waiting.
    readonly property string shortText: remaining < 0 ? ""
        : remaining < 60 ? qsTr("%1s").arg(Math.max(0, Math.ceil(remaining)))
        : qsTr("%1m").arg(Math.ceil(remaining / 60))

    function preference(key, fallback) {
        return typeof settings.value === "function" ? settings.value(key, fallback) : fallback
    }

    function setThen(value) {
        thenAction = value
        if (typeof settings.setValue === "function")
            settings.setValue("sleep.then", value)
        win.showOsd("moon", thenChoices.find(c => c[0] === value)?.[1] ?? value)
    }

    // Arms (or disarms, with 0) the timer and says so.
    function set(value) {
        stopFade(true)
        tick.stop()
        if (value === "file" || value === "playlist") {
            mode = value
            minutes = 0
        } else if (Number(value) > 0) {
            mode = "minutes"
            minutes = Number(value)
            deadline = Date.now() + minutes * 60000
        } else {
            mode = "off"
            minutes = 0
        }
        remaining = -1
        update()
        win.showOsd("moon", describe())
    }

    // off → 15 → 30 → 45 → 60 → 90 → 120 → end of file → off
    function cycle() {
        const order = [0].concat(presets).concat(["file"])
        const index = order.indexOf(current)
        set(index < 0 || index + 1 >= order.length ? 0 : order[index + 1])
    }

    function describe() {
        if (mode === "minutes")
            return qsTr("Sleep in %1 minutes").arg(minutes)
        if (mode === "file")
            return qsTr("Sleep at the end of this file")
        if (mode === "playlist")
            return qsTr("Sleep at the end of the playlist")
        return qsTr("Sleep timer off")
    }

    function onLastFile() {
        return playlist.repeat === "off" && playlist.currentIndex >= playlist.count - 1
    }

    function secondsLeft() {
        if (mode === "minutes")
            return (deadline - Date.now()) / 1000
        if (!player.hasMedia || player.duration <= 0)
            return -1
        if (mode === "playlist" && !onLastFile())
            return -1
        return Math.max(0, player.duration - player.position) / Math.max(0.01, player.speed)
    }

    function update() {
        if (mode === "off")
            return
        const left = secondsLeft()
        remaining = left
        if (left < 0) {
            // Waiting for media or the last file; the Connections below wake it.
            tick.stop()
            stopFade(true)
            return
        }
        // Files are paused just before they end, so the playlist doesn't move on.
        if (left <= 0.6) {
            fire()
            return
        }
        if (left <= fadeSeconds) {
            if (!fading)
                savedVolume = player.volume
            player.volume = savedVolume * Math.max(0, Math.min(1, left / fadeSeconds))
            tick.interval = 500
        } else {
            stopFade(true)
            // Next wake: when the shown minute changes or the fade begins.
            const toMinute = left - Math.floor((left - 0.001) / 60) * 60
            tick.interval = Math.max(200, Math.min(toMinute, left - fadeSeconds) * 1000)
        }
        tick.restart()
    }

    function stopFade(restore) {
        if (!fading)
            return
        if (restore)
            player.volume = savedVolume
        savedVolume = -1
    }

    function fire() {
        const action = thenAction
        const volume = savedVolume
        tick.stop()
        savedVolume = -1
        mode = "off"
        minutes = 0
        remaining = -1
        if (player.hasMedia)
            player.paused = true
        if (volume >= 0)
            player.volume = volume
        if (action === "quit") {
            Qt.quit()
        } else if (action === "suspend") {
            win.showOsd("moon", qsTr("Sleep timer: paused, suspending"))
            system.suspend()
        } else {
            win.showOsd("moon", qsTr("Sleep timer: paused"))
        }
    }

    // The sleep timer's choices as a menu, for the context menu and the
    // control bar: `SleepTimer.Choices { title: … }`.
    component Choices: CmdMenu {
        id: menu
        width: 252
        icon.name: "moon"
        MenuSeparator {
            implicitHeight: 1 + 2 * ui.s2
            enabled: false
            padding: ui.s2
            verticalPadding: ui.s2
            horizontalPadding: ui.s4
            background: null
            contentItem: Rectangle { implicitHeight: 1; color: ui.border }
        }
        Instantiator {
            model: sleepTimer.choices
            delegate: CmdMenuItem {
                required property var modelData
                text: modelData[1]
                glyph: "moon"
                selected: modelData[0] === sleepTimer.current
                onTriggered: sleepTimer.set(modelData[0])
            }
            onObjectAdded: (index, object) => menu.insertItem(index, object)
            onObjectRemoved: (index, object) => menu.removeItem(object)
        }
        Instantiator {
            model: sleepTimer.thenChoices
            delegate: CmdMenuItem {
                required property var modelData
                text: modelData[1]
                glyph: modelData[0] === "quit" ? "power" : modelData[0] === "suspend" ? "moon" : "pause"
                selected: modelData[0] === sleepTimer.thenAction
                onTriggered: sleepTimer.setThen(modelData[0])
            }
            onObjectAdded: (index, object) => menu.insertItem(sleepTimer.choices.length + 1 + index, object)
            onObjectRemoved: (index, object) => menu.removeItem(object)
        }
    }

    Timer {
        id: tick
        repeat: false
        onTriggered: sleep.update()
    }

    // Playback changes move a file-based deadline; only listened to while armed.
    Connections {
        target: player
        enabled: sleep.mode === "file" || sleep.mode === "playlist"
        function onSeekingChanged() { if (!player.seeking) sleep.update() }
        function onSpeedChanged() { sleep.update() }
        function onDurationChanged() { sleep.update() }
        function onHasMediaChanged() { sleep.update() }
        function onFileLoaded() { sleep.update() }
        function onPausedChanged() { if (!player.paused) sleep.update() }
        function onEndReached() {
            if (sleep.mode === "file" || sleep.onLastFile())
                sleep.fire()
        }
    }
    Connections {
        target: playlist
        enabled: sleep.mode === "playlist"
        ignoreUnknownSignals: true
        function onCurrentIndexChanged() { sleep.update() }
        function onCountChanged() { sleep.update() }
        function onRepeatChanged() { sleep.update() }
    }
}
