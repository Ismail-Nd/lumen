import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import Lumen

// The window: layers, auto-hide, drag and drop, and the shared window API
// every component calls (openFiles, showOsd, togglePanel, …). Components own
// their own looks; this file owns only where they sit.
ApplicationWindow {
    id: win
    width: 1120
    height: 680
    // Mini mode goes well below the normal minimum (~480×270).
    minimumWidth: mini ? 200 : 480
    minimumHeight: mini ? 112 : 320
    visible: true
    title: player.hasMedia && player.title !== "" ? player.title + " — Lumen" : "Lumen"
    // The window is clear; the stage and the side panel paint their own glass
    // (or black behind video), so the compositor's blur shows through them.
    color: "transparent"
    background: Item {}
    font.family: ui.font
    font.pixelSize: ui.body

    Material.theme: ui.light ? Material.Light : Material.Dark
    Material.accent: ui.accent
    Material.background: ui.bg
    Material.foreground: ui.text

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    property Tokens ui: Tokens {}

    // ── Window state shared with every component ─────────────────────────
    readonly property bool fullscreen: visibility === Window.FullScreen
    // The open side panel tab ("playlist", "tracks", "video", "audio",
    // "subtitles", "equalizer", "info") or "" when closed.
    property string panel: ""
    // Chrome (top bar, control bar, cursor) shown; hides after idle playback.
    property bool chromeVisible: true
    // Anything that must keep the chrome up (a menu, a drag) bumps this.
    property int chromeHolds: 0
    readonly property bool overlayOpen: commandPalette.visible || shortcuts.visible
    property bool compact: width < 640
    // The compact, pinned mini player (MiniMode.qml): no top bar or side
    // panel, and the controls only show while the pointer is over the window.
    readonly property bool mini: miniMode.active

    function openFiles(urls, append) {
        const list = []
        for (let i = 0; i < urls.length; ++i)
            list.push(urls[i].toString())
        if (list.length === 0)
            return
        if (typeof playlist.addUrls === "function") {
            const first = playlist.addUrls(list, !append)
            if (!append && typeof playlist.playIndex === "function")
                playlist.playIndex(first)
        } else if (!append) {
            player.open(list[0])
        }
    }
    function toggleFullscreen() { win.visibility = win.fullscreen ? Window.Windowed : Window.FullScreen }
    function showOsd(icon, text, value) { osd.show(icon, text, value === undefined ? -1 : value) }
    function togglePanel(name) { win.panel = win.panel === name ? "" : name }
    function openPanel(name) { win.panel = name }
    function openPalette(prefix) { commandPalette.openWith(prefix === undefined ? "" : prefix) }
    function showShortcuts() { shortcuts.open() }
    function toggleMini() { miniMode.toggle() }
    function poke() {
        chromeVisible = true
        hideTimer.restart()
    }

    // ── Auto-hide (design.md §5) ──────────────────────────────────────────
    Timer {
        id: hideTimer
        interval: 1500
        onTriggered: {
            if (player.hasMedia && !player.paused && win.chromeHolds === 0 && !win.overlayOpen
                    && !controlBar.hovered && !topBar.hovered)
                win.chromeVisible = false
        }
    }
    Connections {
        target: player
        function onPausedChanged() { if (player.paused) win.chromeVisible = true; else hideTimer.restart() }
        function onHasMediaChanged() { win.chromeVisible = true; hideTimer.restart() }
        function onMessage(text) { win.showOsd("info", text) }
        function onErrorChanged() { if (player.error !== "") win.showOsd("circle-alert", player.error) }
    }

    Actions { id: actions }
    MiniMode { id: miniMode }
    SleepTimer { id: sleepTimer }

    // Subtitles rise above the control bar while it shows and sink back when
    // it hides. mpv measures the margin on a 720-line canvas.
    readonly property int subtitleLift: player.hasMedia && controlBar.shown && stage.height > 0
        ? Math.round((controlBar.height + controlBar.anchors.bottomMargin + ui.s4) * 720 / stage.height)
        : 22
    onSubtitleLiftChanged: if (player.active) player.set("sub-margin-y", subtitleLift)
    Connections {
        target: player
        function onFileLoaded() { player.set("sub-margin-y", win.subtitleLift) }
    }

    Item {
        id: root
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        // ── Video area: shrinks for a docked side panel when windowed ─────
        Item {
            id: stage
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            width: parent.width - (sidePanel.docked ? sidePanel.width : 0)

            // Mini mode shows its controls only while the pointer is here.
            HoverHandler { id: stageHover }

            Rectangle {
                anchors.fill: parent
                color: player.hasMedia || win.fullscreen ? ui.bgVideo : ui.shell
            }

            // Created with the first file and kept: creating it starts the
            // GPU path, which must never delay the window opening.
            Loader {
                id: videoLoader
                anchors.fill: parent
                active: player.active
                // Closed, the surface would still cover the start screen with
                // the last frame or a cleared, see-through texture; hide it.
                visible: player.hasMedia
                // OpenGL is the fast path; the software renderer only covers
                // a scene graph that has no GL (offscreen, broken drivers).
                sourceComponent: GraphicsInfo.api === GraphicsInfo.Software ? softwareVideo : glVideo
                Component { id: glVideo; MpvVideo { engine: player } }
                Component { id: softwareVideo; MpvSoftwareVideo { engine: player } }
            }

            IdleView {
                id: idleView
                anchors.fill: parent
                visible: !player.hasMedia
                Behavior on opacity { NumberAnimation { duration: 520; easing.type: Easing.OutCubic } }
            }

            // Pointer activity shows the chrome; clicks and wheel act on
            // the video like a classic player.
            MouseArea {
                id: videoMouse
                anchors.fill: parent
                enabled: player.hasMedia
                hoverEnabled: true
                acceptedButtons: Qt.LeftButton | Qt.RightButton | Qt.MiddleButton
                cursorShape: win.chromeVisible || win.mini || !player.hasMedia ? Qt.ArrowCursor : Qt.BlankCursor
                // Mini mode: dragging anywhere on the video moves the window.
                property point pressPoint
                property bool moved: false
                onPressed: mouse => {
                    pressPoint = Qt.point(mouse.x, mouse.y)
                    moved = false
                }
                onPositionChanged: mouse => {
                    win.poke()
                    if (win.mini && !moved && (mouse.buttons & Qt.LeftButton)
                            && Math.abs(mouse.x - pressPoint.x) + Math.abs(mouse.y - pressPoint.y) > 6) {
                        clickTimer.stop()
                        moved = true
                        win.startSystemMove()
                    }
                }
                onClicked: mouse => {
                    if (mouse.button === Qt.RightButton)
                        videoMenu.popupAt(mouse.x, mouse.y)
                    else if (mouse.button === Qt.MiddleButton)
                        player.muted = !player.muted
                    else if (!moved)
                        clickTimer.restart()
                }
                onDoubleClicked: mouse => {
                    if (mouse.button === Qt.LeftButton) {
                        clickTimer.stop()
                        if (win.mini)
                            win.toggleMini()
                        else
                            win.toggleFullscreen()
                    }
                }
                onWheel: wheel => actions.run(wheel.angleDelta.y > 0 ? "volume-up" : "volume-down")
                // A single click pauses, but only once it is clearly not the
                // first half of a double-click.
                Timer {
                    id: clickTimer
                    interval: 220
                    onTriggered: player.togglePause()
                }
            }

            TopBar {
                id: topBar
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                visible: !win.mini
                shown: !win.mini && (!player.hasMedia || win.chromeVisible)
            }

            ControlBar {
                id: controlBar
                visible: player.hasMedia
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                anchors.bottomMargin: win.mini ? ui.s3 : win.compact ? ui.s4 : ui.s6
                width: Math.min(parent.width - (win.mini ? ui.s4 : win.compact ? ui.s6 : ui.s8), 920)
                shown: win.mini ? stageHover.hovered || hovered || win.chromeHolds > 0 : win.chromeVisible
            }

            Osd {
                id: osd
                anchors.left: parent.left
                anchors.leftMargin: ui.s6
                y: topBar.shown ? ui.barHeight + ui.s6 : ui.s6
            }
        }

        SidePanel {
            id: sidePanel
            readonly property bool docked: win.panel !== "" && !win.fullscreen && !win.mini
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.right: parent.right
            width: ui.sidePanel
            visible: !win.mini && (win.panel !== "" || onScreen)
        }

        DropArea {
            anchors.fill: parent
            keys: ["text/uri-list"]
            onEntered: drag => idleView.dragActive = true
            onExited: idleView.dragActive = false
            onDropped: drop => {
                idleView.dragActive = false
                if (drop.hasUrls)
                    win.openFiles(drop.urls, false)
            }
        }
    }

    LogoIntro {
        id: logoIntro
        target: topBar.logo
        above: idleView.dropZone
        onFlying: idleView.opacity = 1
        onLanded: topBar.introHidden = false
    }
    // The opening plays once, on a bare launch; opening a file cuts it short.
    Timer {
        id: introDelay
        interval: 60
        onTriggered: logoIntro.play()
    }
    Connections {
        target: player
        function onHasMediaChanged() { if (player.hasMedia) logoIntro.skip() }
    }

    VideoMenu { id: videoMenu }
    CommandPalette { id: commandPalette }
    ShortcutsOverlay { id: shortcuts }

    Component.onCompleted: {
        if (startFiles.length > 0)
            win.openFiles(startFiles, false)
        else if (typeof settings.value !== "function" || settings.value("intro", true) !== false) {
            topBar.introHidden = true
            idleView.opacity = 0
            introDelay.start()
        }
    }
}
