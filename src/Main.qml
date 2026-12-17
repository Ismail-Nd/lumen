import QtQuick
import QtQuick.Effects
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
    property CommandPalette commandPalette
    property ShortcutsOverlay shortcuts
    readonly property bool overlayOpen: !!commandPalette?.visible || !!shortcuts?.visible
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
    function openPalette(prefix) {
        if (!commandPalette)
            commandPalette = paletteFactory.createObject(win.contentItem)
        commandPalette.openWith(prefix)
    }
    function showShortcuts() {
        if (!shortcuts)
            shortcuts = shortcutsFactory.createObject(win.contentItem)
        shortcuts.open()
    }
    function toggleMini() { miniMode.toggle() }
    function poke() {
        chromeVisible = true
        hideTimer.restart()
    }

    // ── Auto-hide (design.md §5) ──────────────────────────────────────────
    onChromeHoldsChanged: if (chromeHolds === 0 && player.hasMedia) hideTimer.restart()
    Timer {
        id: hideTimer
        interval: 1500
        onTriggered: {
            if (player.hasMedia && !player.paused && win.chromeHolds === 0 && !win.overlayOpen
                    && !controlBar?.hovered && !topBar.hovered)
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
    Connections {
        target: typeof updates !== "undefined" ? updates : null
        function onMessage(text) { win.showOsd("refresh-cw", text) }
    }

    Actions { id: actions }
    MiniMode { id: miniMode }
    SleepTimer { id: sleepTimer }

    // Subtitles rise above the control bar while it shows and sink back when
    // it hides. mpv measures the margin on a 720-line canvas.
    readonly property ControlBar controlBar: controlLoader.item as ControlBar
    readonly property int subtitleLift: player.hasMedia && controlBar?.shown && stage.height > 0
        ? Math.round((controlBar.height + controlLoader.anchors.bottomMargin + ui.s4) * 720 / stage.height)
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
                // When mpv draws the waves (streams) it fills the music band.
                readonly property bool band: player.mpvWaves && !win.mini
                x: 0
                width: parent.width
                height: band ? musicBand.height : parent.height
                y: band ? musicBand.y : 0
                active: player.active
                // Qt needs a visible item to create the first GL framebuffer.
                // Once ready, keep the last frame off the idle screen.
                // Music the window draws itself leaves the surface hidden.
                visible: (player.hasMedia || !player.renderReady) && !(player.visualizing && !player.mpvWaves)
                // OpenGL is the fast path; the software renderer only covers
                // a scene graph that has no GL (offscreen, broken drivers).
                sourceComponent: GraphicsInfo.api === GraphicsInfo.Software ? softwareVideo : glVideo
                Component { id: glVideo; MpvVideo { engine: player } }
                Component { id: softwareVideo; MpvSoftwareVideo { engine: player } }
            }

            // Music: the band the visualizer fills, below the cover and title.
            Item {
                id: musicBand
                readonly property bool music: player.visualizing && !win.mini
                x: 0
                width: parent.width
                height: music ? Math.min(parent.height * 0.30, 260) : parent.height
                y: music ? Math.round(parent.height * 0.58) : 0
            }
            Visualizer {
                visible: player.hasMedia && player.visualizing && !player.mpvWaves && audioScope.ready
                style: player.waveStyle
                x: Math.round((parent.width - width) / 2)
                width: Math.min(parent.width - (win.mini ? ui.s4 : ui.s8 * 2), 1100)
                y: win.mini ? ui.s6 : musicBand.y
                height: win.mini ? parent.height - ui.s6 * 2 - ui.s8 : musicBand.height
            }

            // The mpv waves' band fades out at its ends instead of cutting off.
            Repeater {
                model: videoLoader.band ? 2 : 0
                Rectangle {
                    required property int index
                    readonly property real bandWidth: Math.min(stage.width, videoLoader.height * 1280 / 360)
                    width: Math.min(120, bandWidth / 6)
                    height: videoLoader.height
                    y: videoLoader.y
                    x: index === 0 ? (stage.width - bandWidth) / 2 : (stage.width + bandWidth) / 2 - width
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0; color: index === 0 ? ui.bgVideo : "transparent" }
                        GradientStop { position: 1; color: index === 0 ? "transparent" : ui.bgVideo }
                    }
                }
            }

            // Audio over a visualizer: the cover, title and artist above it.
            Column {
                id: nowPlaying
                visible: player.hasMedia && player.visualizing && !win.mini
                readonly property var tags: player.props.metadata || {}
                readonly property string artist: tags.artist || tags.ARTIST || tags.album_artist || tags.performer || ""
                readonly property string album: tags.album || tags.ALBUM || ""
                readonly property real room: musicBand.y - ui.barHeight - ui.s7 * 2
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: musicBand.top
                anchors.bottomMargin: ui.s6
                width: Math.min(parent.width - ui.s8 * 2, 720)
                spacing: ui.s3
                Component.onCompleted: player.observe("metadata")

                Item {
                    id: coverBox
                    readonly property real side: Math.max(0, Math.min(240, nowPlaying.room - 70))
                    visible: player.coverArt !== "" && side >= 64
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: side
                    height: side + ui.s4
                    RectangularShadow {
                        anchors.fill: cover
                        radius: ui.radius * 2
                        blur: 40
                        spread: 2
                        offset.y: 10
                        color: Qt.rgba(0, 0, 0, 0.55)
                    }
                    Image {
                        id: cover
                        width: coverBox.side
                        height: width
                        source: player.coverArt
                        sourceSize: Qt.size(480, 480)
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                        smooth: true
                        mipmap: true
                        layer.enabled: true
                        layer.effect: MultiEffect {
                            maskEnabled: true
                            maskSource: coverMask
                            maskThresholdMin: 0.5
                            maskSpreadAtMin: 1
                        }
                    }
                    Rectangle {
                        id: coverMask
                        width: cover.width
                        height: cover.height
                        radius: ui.radius * 2
                        visible: false
                        layer.enabled: true
                    }
                }
                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    elide: Text.ElideRight
                    text: player.title
                    color: "#f4f4f6"
                    font.family: ui.font
                    font.pixelSize: 26
                    font.weight: Font.DemiBold
                }
                Text {
                    width: parent.width
                    visible: text !== ""
                    horizontalAlignment: Text.AlignHCenter
                    elide: Text.ElideRight
                    text: [nowPlaying.artist, nowPlaying.album].filter(t => t).join("  ·  ")
                    color: Qt.rgba(1, 1, 1, 0.6)
                    font.family: ui.font
                    font.pixelSize: ui.body
                }
            }

            IdleView {
                id: idleView
                anchors.fill: parent
                visible: !player.hasMedia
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
                    stage.forceActiveFocus()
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

            Loader {
                id: controlLoader
                active: player.active
                visible: player.hasMedia
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                anchors.bottomMargin: win.mini ? ui.s3 : win.compact ? ui.s4 : ui.s6
                width: Math.min(parent.width - (win.mini ? ui.s4 : win.compact ? ui.s6 : ui.s8), 920)
                sourceComponent: ControlBar {
                    shown: win.mini ? stageHover.hovered || hovered || win.chromeHolds > 0 : win.chromeVisible
                }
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

    VideoMenu { id: videoMenu }
    Component { id: paletteFactory; CommandPalette {} }
    Component { id: shortcutsFactory; ShortcutsOverlay {} }

    // Sound waves for audio take the look's colors.
    Binding {
        target: player
        property: "waveColors"
        // Eclipse uses its prism; the other looks run their accent from a
        // deeper, warmer shade to a pale one and back.
        value: ui.eclipse
            ? [ui.prism0.toString(), ui.prism1.toString(), ui.prism2.toString(), ui.prism3.toString()]
            : [ui.mix(ui.accent, Qt.color("#ff5a3d"), 0.35).toString(), ui.accent.toString(),
               ui.mix(ui.accent, Qt.color("#ffffff"), 0.45).toString(), ui.accent.toString()]
    }

    Component.onCompleted: {
        if (typeof settings.value === "function") {
            player.waves = settings.value("waves", true) !== false
            player.waveStyle = settings.value("waves.style", "pulse")
        }
        if (startFiles.length > 0)
            win.openFiles(startFiles, false)
    }
}
