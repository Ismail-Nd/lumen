import QtQuick
import QtQml.Models

// This is the single source for the palette, shortcut sheet and menu. The
// portable Qt sequences stay separate from their labels (e.g. Return → Enter).
Item {
    id: registry

    property real smallSeek: Number(preference("seek.small", 5))
    property real largeSeek: Number(preference("seek.large", 30))
    readonly property var list: makeList()
    // Set by the playlist's Add buttons so the next picked files append.
    property bool appendPicked: false
    readonly property bool typing: win.activeFocusItem instanceof TextInput
                                   || win.activeFocusItem instanceof TextEdit
    readonly property bool blocked: typing || win.overlayOpen || !!urlDialog?.visible || videoMenu.visible
    readonly property var bindings: {
        const result = []
        for (const item of list)
            for (const sequence of item.sequences)
                result.push({ sequence, item })
        return result
    }

    Instantiator {
        model: registry.bindings
        delegate: Shortcut {
            sequence: modelData.sequence
            context: Qt.WindowShortcut
            enabled: !registry.blocked
            autoRepeat: modelData.item.repeatable
            onActivated: modelData.item.run()
        }
    }

    property UrlDialog urlDialog
    Component { id: urlFactory; UrlDialog {} }
    TextEdit { id: clipboard; visible: false; textFormat: TextEdit.PlainText }

    Connections {
        target: settings
        ignoreUnknownSignals: true
        function onChanged(key) {
            if (key === "seek.small") registry.smallSeek = Number(registry.preference(key, 5))
            if (key === "seek.large") registry.largeSeek = Number(registry.preference(key, 30))
        }
    }

    Connections {
        target: picker
        ignoreUnknownSignals: true
        function onFailed(message) {
            registry.appendPicked = false
            win.showOsd("circle-alert", message)
        }
        function onPicked(purpose, urls) {
            const append = registry.appendPicked
            registry.appendPicked = false
            if (!urls.length)
                return
            if (purpose === "files" || purpose === "folder") {
                // The playlist's Add buttons append; Open replaces.
                win.openFiles(urls, append && playlist.count > 0)
            } else if (purpose === "subtitle") {
                player.addSubtitle(urls[0])
                player.set("sub-visibility", true)
                win.showOsd("captions", qsTr("Loading subtitles…"))
            } else if (purpose === "save" && typeof playlist.save === "function") {
                const saved = playlist.save(urls[0])
                win.showOsd(saved ? "list-video" : "circle-alert",
                            saved ? qsTr("Playlist saved") : qsTr("Could not save playlist"))
            }
        }
    }

    Component.onCompleted: {
        for (const key of ["audio-delay", "sub-delay", "sub-scale", "sub-visibility", "video-zoom",
                           "video-rotate", "video-aspect-override"])
            player.observe(key)
    }

    function lookup(id) { return list.find(item => item.id === id) }
    function run(id) {
        const item = lookup(id)
        if (item)
            item.run()
    }
    function preference(key, fallback) {
        return typeof settings.value === "function" ? settings.value(key, fallback) : fallback
    }
    function displayKey(sequence) {
        // Depending on the layout Qt may retain Shift on punctuation.
        if (sequence === "Shift+/") return "?"
        if (/^Shift\+[?@#+]$/.test(sequence)) return sequence.slice(-1)
        return sequence.replace("Left", "←").replace("Right", "→").replace(/\bUp$/, "↑")
                       .replace(/\bDown$/, "↓").replace("PgDown", "PgDn").replace("Return", "Enter")
    }

    function makeList() {
        const items = []
        const files = qsTr("Files"), playback = qsTr("Playback"), seek = qsTr("Seek")
        const sound = qsTr("Audio & subtitles"), video = qsTr("Video")
        const windowGroup = qsTr("Window"), panels = qsTr("Panels")
        function add(id, title, category, icon, keys, run, repeatable = false) {
            const sequences = keys ? keys.split(" ") : []
            const labels = [...new Set(sequences.map(displayKey))]
            const item = {id, title, category, icon, keys: labels.join(" / "), labels, sequences, run, repeatable}
            items.push(item)
            return item
        }

        add("open-file", qsTr("Open file…"), files, "file-video", "Ctrl+O", () => {
            registry.appendPicked = false
            if (typeof picker.openFiles === "function") picker.openFiles()
        })
        add("open-folder", qsTr("Open folder…"), files, "folder-open", "Ctrl+F Ctrl+Shift+O", () => {
            registry.appendPicked = false
            if (typeof picker.openFolder === "function") picker.openFolder()
        })
        add("add-files", qsTr("Add files to playlist…"), files, "plus", "", () => {
            registry.appendPicked = true
            if (typeof picker.openFiles === "function") picker.openFiles()
        })
        add("add-folder", qsTr("Add folder to playlist…"), files, "folder-open", "", () => {
            registry.appendPicked = true
            if (typeof picker.openFolder === "function") picker.openFolder()
        })
        add("open-url", qsTr("Open URL…"), files, "link", "Ctrl+U", () => {
            if (!urlDialog)
                urlDialog = urlFactory.createObject(win.contentItem)
            urlDialog.open()
        })
        add("recent", qsTr("Recent files"), files, "history", "Ctrl+R", () => win.openPalette(">"))
        add("open-subtitle", qsTr("Load subtitles…"), files, "captions", "Alt+O", () => {
            if (typeof picker.openSubtitle === "function") picker.openSubtitle()
        })
        add("download-subtitles", qsTr("Download subtitles"), sound, "globe", "Alt+D", () => {
            if (!player.hasMedia) {
                win.showOsd("globe", qsTr("Open a video first"))
                return
            }
            win.showOsd("globe", qsTr("Searching for subtitles…"))
            onlineSubtitles.fetchBest()
        })
        add("align-subtitles", qsTr("Align subtitles to speech"), sound, "audio-waveform", "Alt+A", () => {
            if (subtitleSync.busy) {
                subtitleSync.cancel()
                win.showOsd("audio-waveform", qsTr("Alignment stopped"))
                return
            }
            win.showOsd("audio-waveform", qsTr("Aligning subtitles to speech…"))
            subtitleSync.alignCurrent()
        })
        add("search-subtitles", qsTr("Search subtitles online…"), sound, "search", "", () => {
            if (typeof win.openPanel === "function") win.openPanel("subtitles")
        })
        add("toggle-online-subtitles", qsTr("Download subtitles automatically"), sound, "globe", "", () => {
            onlineSubtitles.automatic = !onlineSubtitles.automatic
            win.showOsd("globe", onlineSubtitles.automatic ? qsTr("Subtitles will download automatically")
                                                           : qsTr("Automatic subtitle downloads off"))
        })
        add("play-pause", qsTr("Play / pause"), playback, "play", "Space", () => {
            if (!player.hasMedia) {
                run("open-file")
                return
            }
            player.togglePause()
            win.showOsd(player.paused ? "pause" : "play", player.paused ? qsTr("Paused") : qsTr("Playing"))
        })
        add("goto", qsTr("Go to time…"), seek, "clock", "Ctrl+G", () => win.openPalette(":"))
        add("chapters", qsTr("Chapters"), seek, "bookmark", "# Shift+#", () => win.openPalette("#"))
        add("tracks", qsTr("Select track"), sound, "layers", "@ Shift+@", () => win.openPalette("@"))
        add("stop", qsTr("Stop"), playback, "square", "Ctrl+W Ctrl+Space", () => {
            player.stop()
            win.showOsd("square", qsTr("Stopped"))
        })
        add("previous", qsTr("Previous file"), playback, "skip-back", "Ctrl+PgUp", () => {
            if (typeof playlist.previous === "function") playlist.previous()
            win.showOsd("skip-back", qsTr("Previous file"))
        })
        add("next", qsTr("Next file"), playback, "skip-forward", "Ctrl+PgDown", () => {
            if (typeof playlist.next === "function") playlist.next()
            win.showOsd("skip-forward", qsTr("Next file"))
        })
        add("prev-chapter", qsTr("Previous chapter"), seek, "skip-back", "PgUp",
            () => jumpChapter(player.chapter - 1))
        add("next-chapter", qsTr("Next chapter"), seek, "skip-forward", "PgDown",
            () => jumpChapter(player.chapter + 1))

        // KMPlayer's F advances one frame. Enter and F11 are unambiguous
        // fullscreen keys, and D is a convenient neighbour for reverse step.
        add("frame-back", qsTr("Frame back"), playback, "step-back", "Shift+F D", () => step(true), true)
        add("frame-step", qsTr("Frame forward"), playback, "step-forward", "F", () => step(false), true)
        add("speed-up", qsTr("Faster"), playback, "gauge", "C", () => speed(player.speed + 0.1), true)
        add("speed-down", qsTr("Slower"), playback, "gauge", "X", () => speed(player.speed - 0.1), true)
        add("speed-reset", qsTr("Normal speed"), playback, "gauge", "Z", () => speed(1))
        add("loop-a", qsTr("Mark loop start"), playback, "repeat", "F5", () => markLoop(true))
        add("loop-b", qsTr("Mark loop end"), playback, "repeat", "F6", () => markLoop(false))
        add("ab-loop", qsTr("A–B repeat"), playback, "repeat", "F8", () => {
            if (!player.hasMedia) return
            player.cycleAbLoop()
            // Player also reports the resulting state via Main's onMessage.
            win.showOsd("repeat", player.abLoopA < 0 ? qsTr("Loop start set")
                        : player.abLoopB < 0 ? qsTr("Loop end set") : qsTr("Loop cleared"))
        })
        add("repeat", qsTr("Repeat"), playback, "repeat", "R", () => {
            if (playlist.repeat === undefined) return
            playlist.repeat = playlist.repeat === "off" ? "one" : playlist.repeat === "one" ? "all" : "off"
            win.showOsd(playlist.repeat === "one" ? "repeat-1" : "repeat",
                        playlist.repeat === "one" ? qsTr("Repeat one") :
                        playlist.repeat === "all" ? qsTr("Repeat all") : qsTr("Repeat off"))
        })
        add("shuffle", qsTr("Shuffle"), playback, "shuffle", "Ctrl+Shift+R", () => {
            if (playlist.shuffle === undefined) return
            playlist.shuffle = !playlist.shuffle
            win.showOsd("shuffle", playlist.shuffle ? qsTr("Shuffle on") : qsTr("Shuffle off"))
        })
        add("save-playlist", qsTr("Save playlist…"), files, "list-video", "Ctrl+S", () => {
            if (typeof picker.saveFile === "function") picker.saveFile("Lumen.m3u8")
        })

        function seekPair(suffix, modifier, seconds, exact = false) {
            const back = add("seek-back" + suffix, qsTr("Back %1 s").arg(seconds), seek, "rotate-ccw", modifier + "Left",
                () => seekBy(-seconds, exact), true)
            const forward = add("seek-forward" + suffix, qsTr("Forward %1 s").arg(seconds), seek, "rotate-cw", modifier + "Right",
                () => seekBy(seconds, exact), true)
            back.summary = {title: qsTr("Seek ±%1 s").arg(seconds), labels: [modifier + "←/→"]}
            forward.summary = null
        }
        seekPair("", "", smallSeek)
        seekPair("-large", "Ctrl+", largeSeek)
        seekPair("-minute", "Alt+", 60)
        seekPair("-ten", "Ctrl+Alt+", 600)
        seekPair("-exact", "Shift+", 1, true)
        for (let i = 0; i < 10; ++i) {
            const percent = i * 10
            add("seek-" + percent, qsTr("Seek to %1%").arg(percent), seek, "clock", String(i),
                () => seekTo(player.duration * percent / 100))
        }
        add("add-bookmark", qsTr("Add bookmark"), seek, "bookmark-plus", "Ctrl+B P", () => {
            if (!player.path || typeof history.addBookmark !== "function") return
            const time = ui.time(player.position)
            history.addBookmark(player.path, player.position, time)
            win.showOsd("bookmark-plus", qsTr("Bookmark added at %1").arg(time))
        })
        add("copy-timestamp", qsTr("Copy timestamp"), seek, "clock", "Ctrl+C", () => {
            clipboard.text = ui.time(player.position)
            clipboard.selectAll()
            clipboard.copy()
            win.showOsd("clock", qsTr("Copied %1").arg(clipboard.text))
        })

        add("volume-up", qsTr("Volume up"), sound, "volume-2", "Up", () => volume(5), true)
        add("volume-down", qsTr("Volume down"), sound, "volume-1", "Down", () => volume(-5), true)
        add("mute", qsTr("Mute"), sound, "volume-x", "M", () => {
            player.muted = !player.muted
            win.showOsd(player.muted ? "volume-x" : "volume-2", player.muted ? qsTr("Muted") : qsTr("Unmuted"))
        })
        add("cycle-audio", qsTr("Cycle audio"), sound, "audio-lines", "A", () => cycleTrack("audio"))
        add("cycle-sub", qsTr("Cycle subtitles"), sound, "captions", "S Shift+L", () => cycleTrack("sub"))
        add("toggle-sub", qsTr("Show / hide subs"), sound, "captions-off", "Alt+X", () => {
            const show = player.props["sub-visibility"] === false
            player.set("sub-visibility", show)
            win.showOsd(show ? "captions" : "captions-off", show ? qsTr("Subtitles on") : qsTr("Subtitles hidden"))
        })
        add("audio-earlier", qsTr("Audio −0.1 s"), sound, "audio-lines", "Alt+Up", () => delay("audio", -0.1), true)
        add("audio-later", qsTr("Audio +0.1 s"), sound, "audio-lines", "Alt+Down", () => delay("audio", 0.1), true)
        add("audio-sync", qsTr("Reset audio sync"), sound, "audio-lines", "", () => delay("audio", 0))
        add("sub-earlier", qsTr("Subs −0.1 s"), sound, "captions", "Ctrl+Up", () => delay("sub", -0.1), true)
        add("sub-later", qsTr("Subs +0.1 s"), sound, "captions", "Ctrl+Down", () => delay("sub", 0.1), true)
        add("sub-back", qsTr("Subs −0.5 s"), sound, "captions", "[", () => delay("sub", -0.5), true)
        add("sub-forward", qsTr("Subs +0.5 s"), sound, "captions", "]", () => delay("sub", 0.5), true)
        add("sub-back-large", qsTr("Subs −5 s"), sound, "captions", "Ctrl+[", () => delay("sub", -5), true)
        add("sub-forward-large", qsTr("Subs +5 s"), sound, "captions", "Ctrl+]", () => delay("sub", 5), true)
        add("sub-sync", qsTr("Reset sub sync"), sound, "captions", "Ctrl+0", () => delay("sub", 0))
        add("sub-larger", qsTr("Larger subtitles"), sound, "type", "Alt+F1", () => scaleSub(0.1), true)
        add("sub-smaller", qsTr("Smaller subtitles"), sound, "type", "Alt+F2", () => scaleSub(-0.1), true)
        add("sub-normal", qsTr("Reset sub size"), sound, "type", "Alt+F3", () => scaleSub(0))

        add("screenshot", qsTr("Screenshot"), video, "camera", "Ctrl+E Ctrl+A", () => capture(true))
        add("screenshot-video", qsTr("Screenshot without subtitles"), video, "camera", "", () => capture(false))
        add("zoom-in", qsTr("Zoom in"), video, "zoom-in", "+ Shift++", () => zoomBy(0.1), true)
        add("zoom-out", qsTr("Zoom out"), video, "zoom-out", "-", () => zoomBy(-0.1), true)
        add("zoom-reset", qsTr("Reset zoom"), video, "scan", "=", () => zoomBy(0))
        for (const [key, scale] of [[1, 0.5], [2, 1], [3, 2], [4, 1.5]]) {
            add("size-" + scale * 100, qsTr("Window %1%").arg(scale * 100), windowGroup, "monitor",
                "Alt+" + key, () => resizeVideo(scale))
        }
        add("fullscreen", qsTr("Fullscreen"), windowGroup, "maximize", "Return Enter F11", () => {
            win.toggleFullscreen()
            win.showOsd(win.fullscreen ? "maximize" : "minimize", win.fullscreen ? qsTr("Fullscreen") : qsTr("Windowed"))
        })
        add("escape", qsTr("Exit / close panel"), windowGroup, "x", "Esc", () => {
            if (win.panel) win.panel = ""
            else if (win.mini) win.toggleMini()
            else if (win.fullscreen) run("fullscreen")
        })
        add("theme-eclipse", qsTr("Theme: Eclipse"), windowGroup, "sparkles", "", () => {
            if (typeof settings.setValue === "function") settings.setValue("look", "eclipse")
            win.showOsd("sparkles", qsTr("Eclipse theme"))
        })
        add("theme-lumen", qsTr("Theme: Lumen (gold)"), windowGroup, "sparkles", "", () => {
            if (typeof settings.setValue === "function") settings.setValue("look", "lumen")
            win.showOsd("sparkles", qsTr("Lumen theme"))
        })
        add("theme-omarchy", qsTr("Theme: follow Omarchy"), windowGroup, "palette", "", () => {
            if (typeof settings.setValue === "function") settings.setValue("look", "omarchy")
            win.showOsd("palette", qsTr("Omarchy theme"))
        })
        add("theme-mode", qsTr("Theme: cycle dark, light, auto"), windowGroup, "moon", "Ctrl+Shift+D", () => {
            if (typeof settings.setValue !== "function")
                return
            const next = {"auto": "dark", "dark": "light", "light": "auto"}[settings.value("lumen.mode", "auto")] || "auto"
            settings.setValue("lumen.mode", next)
            win.showOsd(next === "light" ? "sun" : "moon",
                        next === "dark" ? qsTr("Dark") : next === "light" ? qsTr("Light") : qsTr("Follow the desktop"))
        })
        add("toggle-waves", qsTr("Sound waves for audio"), windowGroup, "audio-lines", "", () => {
            player.waves = !player.waves
            if (typeof settings.setValue === "function") settings.setValue("waves", player.waves)
            win.showOsd("audio-lines", player.waves ? qsTr("Sound waves on") : qsTr("Sound waves off"))
        })
        for (const style of [["pulse", qsTr("Visualizer: pulse")], ["track", qsTr("Visualizer: whole track")],
                             ["dots", qsTr("Visualizer: dots")], ["bars", qsTr("Visualizer: equalizer bars")],
                             ["line", qsTr("Visualizer: line")], ["mountain", qsTr("Visualizer: mountain")]])
            add("waves-" + style[0], style[1], windowGroup, "audio-lines", "", () => {
                player.waveStyle = style[0]
                player.waves = true
                if (typeof settings.setValue === "function") {
                    settings.setValue("waves.style", style[0])
                    settings.setValue("waves", true)
                }
                win.showOsd("audio-lines", style[1])
            })
        add("check-updates", qsTr("Check for updates"), windowGroup, "refresh-cw", "", () => {
            if (typeof updates !== "undefined") updates.check()
        })
        add("install-update", qsTr("Install the latest Lumen"), windowGroup, "refresh-cw", "", () => {
            if (typeof updates !== "undefined") updates.install()
        })
        add("release-notes", qsTr("What's new in Lumen"), windowGroup, "sparkles", "", () => {
            Qt.openUrlExternally(typeof updates !== "undefined" && updates.url ? updates.url : "https://github.com/Ismail-Nd/lumen/releases")
        })
        add("updates-off", qsTr("Automatic update checks on/off"), windowGroup, "refresh-cw", "", () => {
            const on = typeof settings.value === "function" ? settings.value("updates.check", true) !== false : true
            if (typeof settings.setValue === "function") settings.setValue("updates.check", !on)
            win.showOsd("refresh-cw", on ? qsTr("Update checks off") : qsTr("Update checks on"))
        })
        add("toggle-glass", qsTr("Glass window"), windowGroup, "layers", "Ctrl+Shift+G", () => {
            if (typeof settings.setValue !== "function")
                return
            const on = !settings.value("glass", true)
            settings.setValue("glass", on)
            win.showOsd("layers", on ? qsTr("Glass on") : qsTr("Glass off"))
        })
        add("always-on-top", qsTr("Always on top"), windowGroup, "pin", "Ctrl+T", () => {
            win.flags = win.flags ^ Qt.WindowStaysOnTopHint
            const pinned = win.flags & Qt.WindowStaysOnTopHint
            win.showOsd(pinned ? "pin" : "pin-off", pinned ? qsTr("Always on top") : qsTr("Unpinned"))
        })
        add("mini-mode", qsTr("Mini player"), windowGroup, "picture-in-picture-2", "Ctrl+M", () => win.toggleMini())
        add("sleep-timer", qsTr("Sleep timer"), playback, "moon", "Ctrl+Shift+T", () => sleepTimer.cycle())
        for (const minutes of sleepTimer.presets)
            add("sleep-" + minutes, qsTr("Sleep in %1 minutes").arg(minutes), playback, "moon", "",
                () => sleepTimer.set(minutes))
        add("sleep-file", qsTr("Sleep at the end of this file"), playback, "moon", "", () => sleepTimer.set("file"))
        add("sleep-playlist", qsTr("Sleep at the end of the playlist"), playback, "moon", "",
            () => sleepTimer.set("playlist"))
        add("sleep-off", qsTr("Sleep timer off"), playback, "moon", "", () => sleepTimer.set(0))
        add("sleep-then-pause", qsTr("Sleep timer: then pause"), playback, "moon", "", () => sleepTimer.setThen("pause"))
        add("sleep-then-quit", qsTr("Sleep timer: then quit Lumen"), playback, "moon", "", () => sleepTimer.setThen("quit"))
        add("sleep-then-suspend", qsTr("Sleep timer: then suspend"), playback, "moon", "",
            () => sleepTimer.setThen("suspend"))
        function panel(name, title, icon, key) {
            add("panel-" + name, title, panels, icon, key, () => win.togglePanel(name))
        }
        panel("playlist", qsTr("Playlist"), "list-video", "Ctrl+L")
        panel("tracks", qsTr("Tracks"), "layers", "Ctrl+J")
        panel("video", qsTr("Video settings"), "monitor-play", "Ctrl+Shift+V")
        panel("audio", qsTr("Audio settings"), "audio-lines", "Ctrl+Shift+A")
        panel("subtitles", qsTr("Subtitles"), "captions", "Ctrl+Shift+S")
        panel("equalizer", qsTr("Equalizer"), "sliders-vertical", "Ctrl+Shift+E")
        panel("info", qsTr("Media info"), "info", "Ctrl+I Alt+J")
        add("palette", qsTr("Command palette"), panels, "command", "Ctrl+K Ctrl+P", () => win.openPalette(""))
        // No "Shift+/": on xkb, Shift+/ matches both "Shift+/" and "?", and two
        // Shortcuts matching one key press are ambiguous, so neither fired.
        add("shortcuts", qsTr("Keyboard shortcuts"), panels, "keyboard", "? Shift+? F1", () => win.showShortcuts())
        add("menu", qsTr("Video menu"), panels, "ellipsis", "Menu Shift+F10",
            () => videoMenu.popupAt(win.width / 2, win.height / 2))
        add("quit", qsTr("Quit"), windowGroup, "power", "Q Ctrl+Q", () => Qt.quit())
        return items
    }

    function seekTo(seconds) {
        if (!player.hasMedia) return
        const target = Math.max(0, Math.min(seconds, player.duration || Infinity))
        player.seek(target, true)
        win.showOsd("clock", ui.time(target), player.duration ? target / player.duration : -1)
    }
    function seekBy(seconds, exact) {
        if (!player.hasMedia) return
        const target = Math.max(0, Math.min(player.position + seconds, player.duration || Infinity))
        player.seekRelative(seconds, exact)
        win.showOsd(seconds > 0 ? "rotate-cw" : "rotate-ccw",
                    qsTr("%1  ·  %2 s").arg(ui.time(target)).arg((seconds > 0 ? "+" : "") + seconds),
                    player.duration ? target / player.duration : -1)
    }
    function jumpChapter(index) {
        const chapter = player.chapters[index]
        if (!chapter) {
            win.showOsd("bookmark", qsTr("No chapter in this direction"))
            return
        }
        player.setChapter(index)
        win.showOsd("bookmark", chapter.title || qsTr("Chapter %1").arg(index + 1))
    }
    function step(back) {
        if (!player.hasMedia) return
        player.frameStep(back)
        win.showOsd(back ? "step-back" : "step-forward", back ? qsTr("Previous frame") : qsTr("Next frame"))
    }
    function markLoop(start) {
        if (!player.hasMedia) return
        if (!start && (player.abLoopA < 0 || player.abLoopA >= player.position)) {
            win.showOsd("repeat", qsTr("Set a loop start before this point"))
            return
        }
        if (start) player.set("ab-loop-b", "no")
        player.set(start ? "ab-loop-a" : "ab-loop-b", player.position)
        win.showOsd("repeat", (start ? qsTr("Loop start %1") : qsTr("Loop end %1")).arg(ui.time(player.position)))
    }
    function speed(value) {
        player.speed = Math.round(value * 100) / 100
        win.showOsd("gauge", qsTr("%1×").arg(player.speed), Math.min(1, player.speed / 4))
    }
    function volume(delta) {
        player.volume += delta
        if (delta > 0) player.muted = false
        const level = Math.round(player.volume)
        win.showOsd(player.muted ? "volume-x" : "volume-2",
                    (level > 100 ? qsTr("Volume %1% · May clip") : qsTr("Volume %1%")).arg(level), level / 200)
    }
    function trackName(track) {
        return [track.title, track.lang, track.codec].filter(Boolean).join(" · ") || qsTr("Track %1").arg(track.id)
    }
    function selectTrack(type, track) {
        player.setTrack(type, track ? track.id : "no")
        if (type === "sub" && track) player.set("sub-visibility", true)
        win.showOsd(type === "sub" ? "captions" : "audio-lines", track ? trackName(track) : qsTr("Subtitles off"))
    }
    function cycleTrack(type) {
        const tracks = player.tracks.filter(t => t.type === type)
        if (!tracks.length) {
            win.showOsd("info", type === "sub" ? qsTr("No subtitles") : qsTr("No audio tracks"))
            return
        }
        const next = tracks.findIndex(t => t.selected) + 1
        selectTrack(type, tracks[next] || (type === "sub" ? null : tracks[0]))
    }
    function delay(type, delta) {
        const key = type + "-delay"
        const value = delta ? Math.round(((player.props[key] || 0) + delta) * 10) / 10 : 0
        player.set(key, value)
        win.showOsd(type === "sub" ? "captions" : "audio-lines",
                    (type === "sub" ? qsTr("Subtitle delay %1 s") : qsTr("Audio delay %1 s")).arg(value))
    }
    function scaleSub(delta) {
        const scale = delta ? Math.min(5, Math.max(0.1, (player.props["sub-scale"] || 1) + delta)) : 1
        player.set("sub-scale", scale)
        if (typeof settings.setValue === "function") settings.setValue("sub.scale", scale)
        win.showOsd("type", qsTr("Subtitle size %1%").arg(Math.round(scale * 100)), scale / 5)
    }
    function zoomBy(delta) {
        const zoom = delta ? Math.min(2, Math.max(-2, (player.props["video-zoom"] || 0) + delta)) : 0
        player.set("video-zoom", zoom)
        win.showOsd("scan", qsTr("Zoom %1%").arg(Math.round(Math.pow(2, zoom) * 100)), (zoom + 2) / 4)
    }
    function resizeVideo(scale) {
        if (!player.hasVideo) return
        win.showNormal()
        win.width = Math.round(player.videoWidth * scale)
        win.height = Math.round(player.videoHeight * scale)
        win.showOsd("monitor", qsTr("Window %1%").arg(scale * 100))
    }
    function capture(subtitles) {
        if (!player.hasVideo) return
        win.showOsd("camera", qsTr("Saving screenshot…"))
        player.screenshot(preference("screenshot.folder", ""), subtitles)
    }
}
