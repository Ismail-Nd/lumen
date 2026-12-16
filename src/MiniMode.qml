import QtQuick

// Mini mode: a small, pinned, floating player in the bottom-right corner of
// the screen, KMPlayer style. Remembers how the window was and puts it back
// on exit. On Hyprland the compositor places the window (Lua dispatchers via
// `system.dispatch`, all async); elsewhere Qt resizes it and keeps it on top.
QtObject {
    id: mini

    property bool active: false
    readonly property int margin: 24
    readonly property int miniWidth: 480

    // How the window was before mini mode.
    property var saved: null
    // Hyprland: the window's address and state, from the query on entry.
    property var hypr: null
    property bool pending: false

    function miniHeight() {
        if (!player.hasVideo || player.videoWidth <= 0 || player.videoHeight <= 0)
            return 270
        return Math.round(Math.max(200, Math.min(400, miniWidth * player.videoHeight / player.videoWidth)))
    }

    function toggle() {
        if (active)
            exit()
        else
            enter()
    }

    function enter() {
        if (active)
            return
        saved = {
            x: win.x, y: win.y, width: win.width, height: win.height,
            fullscreen: win.fullscreen, maximized: win.visibility === Window.Maximized,
            flags: win.flags, panel: win.panel
        }
        win.panel = ""
        active = true
        if (saved.fullscreen || saved.maximized)
            win.showNormal()
        if (system.hyprland) {
            pending = true
            system.queryWindow()
        } else {
            const w = miniWidth, h = miniHeight()
            win.width = w
            win.height = h
            win.x = win.screen.virtualX + win.screen.width - w - margin
            win.y = win.screen.virtualY + win.screen.height - h - margin
            win.flags = win.flags | Qt.WindowStaysOnTopHint
        }
        win.showOsd("picture-in-picture-2", qsTr("Mini player"))
    }

    function exit() {
        if (!active)
            return
        active = false
        pending = false
        const state = saved || {}
        if (system.hyprland && hypr) {
            const target = "address:" + hypr.address
            const commands = []
            if (!hypr.pinned)
                commands.push(`hl.dsp.window.pin({ action = "off", window = "${target}" })`)
            if (!hypr.floating) {
                commands.push(`hl.dsp.window.float({ action = "off", window = "${target}" })`)
            } else {
                commands.push(`hl.dsp.window.resize({ x = ${hypr.width}, y = ${hypr.height}, relative = false, window = "${target}" })`)
                commands.push(`hl.dsp.window.move({ x = ${hypr.x}, y = ${hypr.y}, relative = false, window = "${target}" })`)
            }
            system.dispatch(commands)
        } else if (state.width) {
            win.flags = state.flags
            win.width = state.width
            win.height = state.height
            win.x = state.x
            win.y = state.y
        }
        hypr = null
        if (state.fullscreen)
            win.showFullScreen()
        else if (state.maximized)
            win.showMaximized()
        if (state.panel)
            win.panel = state.panel
        saved = null
    }

    // Hyprland answered where the window is: float, size, place and pin it.
    readonly property Connections queried: Connections {
        target: system
        ignoreUnknownSignals: true
        function onWindowQueried(window, monitor) {
            if (!mini.pending || !mini.active)
                return
            mini.pending = false
            if (!window || !window.address || !monitor || monitor.width === undefined) {
                // Not found (yet): fall back to a plain resize.
                win.width = mini.miniWidth
                win.height = mini.miniHeight()
                return
            }
            mini.hypr = {
                address: window.address, floating: !!window.floating, pinned: !!window.pinned,
                x: window.at[0], y: window.at[1], width: window.size[0], height: window.size[1]
            }
            // Monitor sizes are in device pixels; windows are placed in
            // layout (logical) pixels. reserved is [left, top, right, bottom].
            const scale = monitor.scale || 1
            const turned = (monitor.transform || 0) % 2 === 1
            const mw = Math.round((turned ? monitor.height : monitor.width) / scale)
            const mh = Math.round((turned ? monitor.width : monitor.height) / scale)
            const reserved = monitor.reserved || [0, 0, 0, 0]
            const w = mini.miniWidth, h = mini.miniHeight()
            const x = monitor.x + mw - (reserved[2] || 0) - w - mini.margin
            const y = monitor.y + mh - (reserved[3] || 0) - h - mini.margin
            const target = "address:" + window.address
            const commands = []
            if (!window.floating)
                commands.push(`hl.dsp.window.float({ action = "on", window = "${target}" })`)
            commands.push(`hl.dsp.window.resize({ x = ${w}, y = ${h}, relative = false, window = "${target}" })`)
            commands.push(`hl.dsp.window.move({ x = ${x}, y = ${y}, relative = false, window = "${target}" })`)
            if (!window.pinned)
                commands.push(`hl.dsp.window.pin({ action = "on", window = "${target}" })`)
            system.dispatch(commands)
        }
    }
}
