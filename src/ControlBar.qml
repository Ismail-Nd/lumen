import QtQuick
import QtQuick.Controls

// The floating control bar (design.md §4.3): a glass card with the seek bar
// on top and the transport, time and panel toggles below. In a compact
// window it is one 44px row with the seek bar as a line along its top edge.
// Rises 8px and fades in with the chrome.
Item {
    id: bar
    property bool shown: true
    readonly property bool hovered: (hover.hovered && body.visible) || speedMenu.opened || sleepMenu.opened
    readonly property bool compact: win.compact
    // Mini mode keeps only play/pause, the seek line, the time and the way back.
    readonly property bool mini: win.mini

    height: compact ? 44 : ui.controlBarHeight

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

    // Whole seconds only: the text below re-evaluates once a second, not per frame.
    readonly property int second: Math.floor(player.position)
    readonly property int total: Math.floor(player.duration)
    property bool remaining: typeof settings !== "undefined" && typeof settings.value === "function"
                             ? !!settings.value("remainingTime", false) : false

    function speedLabel(s) {
        return (Math.round(s * 100) / 100) + "×"
    }

    HoverHandler { id: hover }

    Item {
        id: body
        anchors.fill: parent
        opacity: bar.reveal
        visible: bar.reveal > 0
        transform: Translate { y: (1 - bar.reveal) * ui.rise }

        ChromeShadow { anchors.fill: parent }

        Rectangle {
            id: card
            anchors.fill: parent
            radius: ui.radius
            color: ui.glass
            border.width: 1
            border.color: ui.border
        }

        // The card swallows clicks so they don't pause the video, but lets
        // the wheel through to the volume.
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            onWheel: w => w.accepted = false
        }

        SeekBar {
            id: seekBar
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: bar.compact ? ui.s1 : ui.s5
            anchors.rightMargin: bar.compact ? ui.s1 : ui.s5
            y: bar.compact ? -7 : 4
            height: 16
            restThickness: bar.compact ? 2 : 3
        }

        // Buffering: an indeterminate 2px accent line along the top of the track.
        Item {
            visible: player.buffering
            anchors.left: seekBar.left
            anchors.right: seekBar.right
            y: seekBar.y + (bar.compact ? 0 : 1)
            height: 2
            clip: true
            Rectangle {
                id: runner
                width: parent.width * 0.25
                height: 2
                radius: 1
                color: ui.accent
                NumberAnimation on x {
                    running: player.buffering && bar.visible && body.visible
                    loops: Animation.Infinite
                    from: -runner.width
                    to: runner.parent.width
                    duration: 1100
                    easing.type: Easing.InOutQuad
                }
            }
        }

        // ── Controls row ─────────────────────────────────────────────────
        Item {
            id: controls
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.leftMargin: ui.s3
            anchors.rightMargin: ui.s3
            anchors.bottomMargin: bar.compact ? ui.s4 : ui.s2
            height: ui.iconButton

            Row {
                id: lead
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                spacing: ui.s1

                IconButton {
                    visible: !bar.mini
                    icon: "skip-back"
                    tip: actions.lookup("previous").title + " (" + actions.lookup("previous").keys + ")"
                    onClicked: actions.run("previous")
                }
                IconButton {
                    icon: player.paused ? "play" : "pause"
                    tip: player.paused ? qsTr("Play (Space)") : qsTr("Pause (Space)")
                    filled: true
                    tint: ui.text
                    onClicked: player.togglePause()
                }
                IconButton {
                    visible: !bar.mini
                    icon: "skip-forward"
                    tip: actions.lookup("next").title + " (" + actions.lookup("next").keys + ")"
                    onClicked: actions.run("next")
                }

                Item { width: bar.mini ? ui.s1 : ui.s4; height: 1 }

                // 0:42:10 / 1:58:00 — click for the time remaining.
                Item {
                    anchors.verticalCenter: parent.verticalCenter
                    width: timeRow.implicitWidth + ui.s4
                    height: ui.rowCompact
                    Rectangle {
                        anchors.fill: parent
                        radius: ui.radius
                        color: timeArea.containsMouse ? ui.fillRest : "transparent"
                    }
                    Row {
                        id: timeRow
                        anchors.centerIn: parent
                        Text {
                            text: bar.remaining && bar.total > 0
                                  ? "−" + ui.time(Math.max(0, bar.total - bar.second)) : ui.time(bar.second)
                            color: ui.text
                            font.family: ui.font
                            font.pixelSize: ui.small
                            font.features: { "tnum": 1 }
                        }
                        Text {
                            text: " / " + ui.time(bar.total)
                            visible: bar.total > 0
                            color: ui.textMuted
                            font.family: ui.font
                            font.pixelSize: ui.small
                            font.features: { "tnum": 1 }
                        }
                    }
                    MouseArea {
                        id: timeArea
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            bar.remaining = !bar.remaining
                            if (typeof settings !== "undefined" && typeof settings.setValue === "function")
                                settings.setValue("remainingTime", bar.remaining)
                        }
                    }
                }
            }

            Row {
                id: tail
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: ui.s1

                // Armed sleep timer: moon, minutes left and an accent dot;
                // click for the same choices as the context menu.
                AbstractButton {
                    id: sleepButton
                    visible: sleepTimer.armed && !bar.mini
                    anchors.verticalCenter: parent.verticalCenter
                    height: ui.iconButton
                    implicitWidth: sleepRow.implicitWidth + ui.s3 * 2
                    hoverEnabled: true
                    focusPolicy: Qt.NoFocus
                    background: Rectangle {
                        radius: ui.radius
                        color: sleepButton.down ? ui.fillPressed : sleepButton.hovered || sleepMenu.opened ? ui.fillRest : "transparent"
                    }
                    contentItem: Item {
                        Row {
                            id: sleepRow
                            anchors.centerIn: parent
                            spacing: ui.s2
                            Glyph {
                                anchors.verticalCenter: parent.verticalCenter
                                name: "moon"
                                size: ui.iconSize
                                color: sleepButton.hovered ? ui.text : ui.icon
                            }
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                visible: text !== ""
                                text: sleepTimer.shortText
                                color: ui.text
                                font.family: ui.font
                                font.pixelSize: ui.small
                                font.features: { "tnum": 1 }
                            }
                        }
                        Rectangle {
                            width: 4
                            height: 4
                            radius: 2
                            color: ui.accent
                            anchors.horizontalCenter: sleepRow.horizontalCenter
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: 1
                        }
                    }
                    ToolTip.visible: hovered && !sleepMenu.opened
                    ToolTip.delay: 400
                    ToolTip.text: qsTr("%1 (Ctrl+Shift+T)").arg(sleepTimer.describe())
                    onClicked: sleepMenu.opened ? sleepMenu.dismiss() : sleepMenu.popup(sleepButton, 0, -sleepMenu.height - ui.s2)

                    SleepTimer.Choices {
                        id: sleepMenu
                        onAboutToShow: win.chromeHolds += 1
                        onClosed: win.chromeHolds = Math.max(0, win.chromeHolds - 1)
                    }
                }

                VolumeSlider {
                    visible: !bar.mini
                    anchors.verticalCenter: parent.verticalCenter
                    showSlider: !bar.compact
                }

                ChromeTextButton {
                    id: speedButton
                    visible: !bar.compact
                    anchors.verticalCenter: parent.verticalCenter
                    ghost: true
                    mono: true
                    height: ui.iconButton
                    implicitWidth: Math.max(ui.iconButton + ui.s4, contentItem.implicitWidth + ui.s4 * 2)
                    ink: hovered || player.speed !== 1 ? ui.text : ui.icon
                    text: bar.speedLabel(player.speed)
                    tip: qsTr("Playback speed (C / X / Z)")
                    onClicked: speedMenu.opened ? speedMenu.close() : speedMenu.open()

                    Popup {
                        id: speedMenu
                        readonly property var presets: [0.25, 0.5, 0.75, 1, 1.25, 1.5, 1.75, 2, 3, 4]
                        x: (speedButton.width - width) / 2
                        y: -height - ui.s4
                        width: 120
                        padding: ui.s3
                        enter: null
                        exit: null
                        focus: true
                        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
                        onOpened: win.chromeHolds += 1
                        onClosed: win.chromeHolds = Math.max(0, win.chromeHolds - 1)

                        background: Item {
                            ChromeShadow { anchors.fill: parent }
                            Rectangle {
                                anchors.fill: parent
                                radius: ui.radius
                                color: ui.surfaceRaised
                                border.width: 1
                                border.color: ui.border
                            }
                        }

                        contentItem: Column {
                            spacing: ui.s1
                            LayoutMirroring.enabled: win.rightToLeft
                            LayoutMirroring.childrenInherit: true
                            Repeater {
                                model: speedMenu.presets
                                AbstractButton {
                                    id: speedRow
                                    required property real modelData
                                    readonly property bool current: Math.abs(player.speed - modelData) < 0.001
                                    width: parent.width
                                    height: ui.row
                                    hoverEnabled: true
                                    focusPolicy: Qt.NoFocus
                                    background: Rectangle {
                                        radius: ui.radius
                                        color: speedRow.down ? ui.fillHover : speedRow.hovered ? ui.fillRest : "transparent"
                                    }
                                    contentItem: Item {
                                        Glyph {
                                            visible: speedRow.current
                                            anchors.left: parent.left
                                            anchors.leftMargin: ui.s3
                                            anchors.verticalCenter: parent.verticalCenter
                                            name: "check"
                                            size: 12
                                            color: ui.accent
                                        }
                                        Text {
                                            anchors.left: parent.left
                                            anchors.leftMargin: ui.s3 + 12 + ui.s4
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: speedRow.modelData === 1 ? qsTr("Normal") : bar.speedLabel(speedRow.modelData)
                                            color: ui.text
                                            font.family: ui.font
                                            font.pixelSize: ui.body
                                            font.features: { "tnum": 1 }
                                        }
                                    }
                                    onClicked: {
                                        player.speed = modelData
                                        win.showOsd("gauge", bar.speedLabel(modelData))
                                        speedMenu.close()
                                    }
                                }
                            }
                        }
                    }
                }

                IconButton {
                    visible: !bar.compact
                    icon: "captions"
                    tip: qsTr("Subtitles")
                    active: win.panel === "subtitles"
                    onClicked: win.togglePanel("subtitles")
                }
                IconButton {
                    visible: !bar.compact
                    icon: "audio-lines"
                    tip: qsTr("Audio")
                    active: win.panel === "audio"
                    onClicked: win.togglePanel("audio")
                }
                IconButton {
                    visible: !bar.mini
                    icon: "list-video"
                    tip: qsTr("Playlist (Ctrl+L)")
                    active: win.panel === "playlist"
                    onClicked: win.togglePanel("playlist")
                }
                IconButton {
                    visible: !bar.mini
                    icon: "sliders-horizontal"
                    tip: qsTr("Video settings")
                    active: win.panel === "video"
                    onClicked: win.togglePanel("video")
                }
                IconButton {
                    icon: "picture-in-picture-2"
                    tip: bar.mini ? qsTr("Exit mini player (Esc)") : qsTr("Mini player (Ctrl+M)")
                    active: bar.mini
                    onClicked: win.toggleMini()
                }
                IconButton {
                    visible: !bar.mini
                    icon: win.fullscreen ? "minimize" : "maximize"
                    tip: win.fullscreen ? qsTr("Exit fullscreen (Enter)") : qsTr("Fullscreen (Enter)")
                    onClicked: win.toggleFullscreen()
                }
            }
        }
    }
}
