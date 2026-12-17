import QtQuick

// The 40px top bar (design.md §4.1–4.3). Idle: solid background with a
// hairline, the wordmark and the app buttons. Playing: an overlay on a
// top shade with the title and stream facts; it fades and drops in with
// the rest of the chrome.
Item {
    id: bar
    property bool shown: true
    readonly property bool hovered: hover.hovered && body.visible
    readonly property bool idle: !player.hasMedia

    height: ui.barHeight

    // 0 hidden … 1 shown; drives opacity and the 8px drop (§5).
    property real reveal: 1
    onShownChanged: {
        revealAnim.stop()
        revealAnim.to = shown ? 1 : 0
        revealAnim.duration = shown ? ui.enter : ui.chromeHide
        revealAnim.start()
    }
    NumberAnimation {
        id: revealAnim
        target: bar
        property: "reveal"
        easing.type: Easing.Bezier
        easing.bezierCurve: ui.easeOut
    }

    // "1080p · HEVC · 5.1" from the video size and the selected tracks.
    // Bound to tracks and size only, never to the position.
    readonly property string meta: {
        const parts = []
        const h = player.videoHeight
        if (player.hasVideo && h > 0)
            parts.push(h >= 2000 ? "4K" : h >= 1400 ? "1440p" : h >= 1000 ? "1080p" : h >= 700 ? "720p"
                     : h >= 560 ? "576p" : h >= 460 ? "480p" : h + "p")
        const tracks = player.tracks
        let video = null, audio = null
        for (let i = 0; i < tracks.length; ++i) {
            const t = tracks[i]
            if (!t.selected)
                continue
            if (t.type === "video" && !video)
                video = t
            else if (t.type === "audio" && !audio)
                audio = t
        }
        const names = { hevc: "HEVC", h264: "H.264", av1: "AV1", vp9: "VP9", vp8: "VP8", mpeg2video: "MPEG-2",
                        mpeg4: "MPEG-4", aac: "AAC", ac3: "AC-3", eac3: "E-AC-3", dts: "DTS", truehd: "TrueHD",
                        flac: "FLAC", opus: "Opus", mp3: "MP3", vorbis: "Vorbis" }
        if (video && video.codec)
            parts.push(names[video.codec] || String(video.codec).toUpperCase())
        else if (!player.hasVideo && audio && audio.codec)
            parts.push(names[audio.codec] || String(audio.codec).toUpperCase())
        if (audio) {
            const ch = audio["demux-channel-count"]
            if (ch === 1) parts.push(qsTr("Mono"))
            else if (ch === 2) parts.push(qsTr("Stereo"))
            else if (ch === 6) parts.push("5.1")
            else if (ch === 8) parts.push("7.1")
            else if (ch > 0) parts.push(qsTr("%Ln ch", "", ch))
        }
        return parts.join(" · ")
    }

    HoverHandler { id: hover }

    Item {
        id: body
        anchors.fill: parent
        opacity: bar.reveal
        visible: bar.reveal > 0
        transform: Translate { y: (bar.reveal - 1) * ui.rise }

        // Idle: solid bar with a hairline under it.
        Rectangle {
            anchors.fill: parent
            visible: bar.idle
            color: "transparent"
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: ui.hairline
            }
        }

        // Playing: black .55 → 0 shade over 120px so the text reads on any frame.
        Rectangle {
            visible: !bar.idle
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: 120
            gradient: Gradient {
                GradientStop { position: 0; color: Qt.rgba(0, 0, 0, 0.55) }
                GradientStop { position: 0.45; color: Qt.rgba(0, 0, 0, 0.22) }
                GradientStop { position: 1; color: Qt.rgba(0, 0, 0, 0) }
            }
        }

        // ── Left ─────────────────────────────────────────────────────────
        Row {
            id: lead
            anchors.left: parent.left
            anchors.leftMargin: bar.idle ? ui.s6 : ui.s4
            anchors.right: tail.left
            anchors.rightMargin: ui.s6
            anchors.verticalCenter: parent.verticalCenter
            spacing: ui.s4

            // Idle wordmark.
            Image {
                visible: bar.idle
                anchors.verticalCenter: parent.verticalCenter
                width: 18
                height: 18
                source: "qrc:/lumen-64.png"
                sourceSize: Qt.size(36, 36)
                smooth: true
                mipmap: true
            }
            Text {
                visible: bar.idle
                anchors.verticalCenter: parent.verticalCenter
                text: "Lumen"
                color: ui.text
                font.family: ui.font
                font.pixelSize: ui.title
                font.weight: Font.DemiBold
            }

            // Playing: back to the start screen, title and facts.
            IconButton {
                visible: !bar.idle
                anchors.verticalCenter: parent.verticalCenter
                icon: "chevron-left"
                tip: qsTr("Close video")
                overVideo: true
                onClicked: actions.run("stop")
            }
            Text {
                id: titleText
                visible: !bar.idle
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, lead.width - ui.iconButton - metaText.implicitWidth - ui.s4 * 2)
                text: player.title
                elide: Text.ElideRight
                color: "white"
                font.family: ui.font
                font.pixelSize: ui.title
                font.weight: Font.Medium
            }
            Text {
                id: metaText
                visible: !bar.idle && bar.meta !== "" && !win.compact
                anchors.verticalCenter: parent.verticalCenter
                text: "· " + bar.meta
                color: Qt.rgba(1, 1, 1, 0.65)
                font.family: ui.font
                font.pixelSize: ui.caption
            }
        }

        // ── Right ────────────────────────────────────────────────────────
        Row {
            id: tail
            anchors.right: parent.right
            anchors.rightMargin: ui.s4
            anchors.verticalCenter: parent.verticalCenter
            spacing: ui.s1

            // A newer release is out: a quiet pill that opens its notes.
            ChromeTextButton {
                visible: bar.idle && typeof updates !== "undefined" && updates.available
                anchors.verticalCenter: parent.verticalCenter
                text: typeof updates !== "undefined" ? qsTr("Update %1").arg(updates.latest) : ""
                tip: qsTr("Lumen %1 is out. Update with your package manager (yay -Syu); click for what's new.")
                    .arg(typeof updates !== "undefined" ? updates.latest : "")
                onClicked: Qt.openUrlExternally(updates.url)
            }
            IconButton {
                // One click flips between light and dark; Ctrl+Shift+D also
                // offers following the desktop. The Omarchy look follows the
                // desktop theme alone, so it has no switch.
                visible: bar.idle && !ui.omarchy
                icon: ui.light ? "moon" : "sun"
                tip: ui.light ? qsTr("Dark theme (Ctrl+Shift+D)") : qsTr("Light theme (Ctrl+Shift+D)")
                onClicked: {
                    if (typeof settings.setValue === "function")
                        settings.setValue("lumen.mode", ui.light ? "dark" : "light")
                }
            }
            IconButton {
                visible: bar.idle
                icon: "command"
                tip: qsTr("Command palette (Ctrl+K)")
                onClicked: win.openPalette("")
            }
            IconButton {
                visible: bar.idle
                icon: "folder-open"
                tip: qsTr("Open file (Ctrl+O)")
                onClicked: actions.run("open-file")
            }
            IconButton {
                visible: bar.idle
                icon: "keyboard"
                tip: qsTr("Keyboard shortcuts (?)")
                onClicked: win.showShortcuts()
            }

            IconButton {
                visible: !bar.idle
                icon: "panel-right"
                tip: qsTr("Side panel (Ctrl+L)")
                active: win.panel !== ""
                overVideo: true
                onClicked: win.togglePanel(win.panel === "" ? "playlist" : win.panel)
            }
            IconButton {
                visible: !bar.idle
                icon: win.fullscreen ? "minimize" : "maximize"
                tip: win.fullscreen ? qsTr("Exit fullscreen (Enter)") : qsTr("Fullscreen (Enter)")
                overVideo: true
                onClicked: win.toggleFullscreen()
            }
        }
    }
}
