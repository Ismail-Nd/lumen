import QtQuick

FocusScope {
    id: panelHost
    readonly property var tabs: [
        ["playlist", qsTr("Playlist"), "list-video", "PanelPlaylist.qml"],
        ["tracks", qsTr("Tracks"), "layers", "PanelTracks.qml"],
        ["video", qsTr("Video"), "monitor-play", "PanelVideo.qml"],
        ["audio", qsTr("Audio"), "audio-lines", "PanelAudio.qml"],
        ["subtitles", qsTr("Subtitles"), "captions", "PanelSubtitles.qml"],
        ["equalizer", qsTr("Equalizer"), "sliders-vertical", "PanelEqualizer.qml"],
        ["info", qsTr("Media info"), "info", "PanelInfo.qml"]
    ]
    readonly property var tab: tabs.find(entry => entry[0] === win.panel)
    readonly property PanelEqState eq: PanelEqState {}
    readonly property bool reduced: typeof settings.value === "function" && settings.value("reduceMotion", false)
    implicitWidth: ui.sidePanel
    onVisibleChanged: if (visible) forceActiveFocus()
    Keys.onShortcutOverride: event => {
        if (event.key === Qt.Key_Escape)
            event.accepted = true
    }
    Keys.onEscapePressed: win.panel = ""
    // Still partly on screen while the close spring runs, so Main.qml keeps
    // the panel visible until it has slid away.
    readonly property bool onScreen: Math.abs(slide.x) < panelHost.width - 0.5
    transform: Translate {
        id: slide
        x: win.panel ? 0 : (win.rightToLeft ? -1 : 1) * panelHost.width
        Behavior on x {
            enabled: !panelHost.reduced
            SpringAnimation { spring: 6; damping: 1; epsilon: 0.25 }
        }
    }
    Rectangle {
        anchors.fill: parent
        color: win.fullscreen ? ui.glass : ui.surface
        Rectangle {
            anchors.left: parent.left
            width: 1
            height: parent.height
            color: win.fullscreen ? ui.border : ui.hairline
        }
        // The fullscreen drawer covers the stage's pause and wheel handlers.
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            onWheel: event => event.accepted = true
            onPressed: panelHost.forceActiveFocus()
        }
    }
    Item {
        id: header
        width: parent.width
        height: ui.barHeight
        PanelText {
            anchors.left: parent.left
            anchors.leftMargin: ui.s6
            anchors.right: closeButton.left
            anchors.verticalCenter: parent.verticalCenter
            font.pixelSize: ui.title
            font.weight: Font.Medium
            text: panelHost.tab?.[1] ?? ""
        }
        PanelIconButton {
            id: closeButton
            anchors.right: parent.right
            anchors.rightMargin: ui.s3
            anchors.verticalCenter: parent.verticalCenter
            icon: "x"
            tip: qsTr("Close (Esc)")
            onClicked: win.panel = ""
        }
    }
    Row {
        id: strip
        anchors.top: header.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: ui.s1
        Repeater {
            model: panelHost.tabs
            PanelIconButton {
                id: tabButton
                required property var modelData
                readonly property bool chosen: modelData[0] === win.panel
                width: Math.floor((panelHost.width - ui.s3 * 2 + ui.s1) / panelHost.tabs.length) - ui.s1
                height: ui.row
                icon: modelData[2]
                tip: modelData[1]
                highlighted: chosen
                focusPolicy: Qt.StrongFocus
                onClicked: win.panel = modelData[0]
                background: Rectangle {
                    radius: ui.radius
                    color: tabButton.chosen ? ui.fillHover : tabButton.hovered ? ui.fillRest : "transparent"
                    border.color: ui.accent
                    border.width: tabButton.visualFocus ? 1 : 0
                    Rectangle {
                        visible: tabButton.chosen
                        anchors.bottom: parent.bottom
                        width: parent.width
                        height: ui.s1
                        color: ui.accent
                    }
                }
            }
        }
    }
    Rectangle {
        anchors.top: strip.bottom
        width: parent.width
        height: 1
        color: ui.hairline
    }
    Loader {
        anchors.fill: parent
        anchors.topMargin: ui.barHeight + ui.row + 1
        active: !!panelHost.tab
        source: panelHost.tab?.[3] ?? ""
        focus: true
        onLoaded: (item as Item).forceActiveFocus()
    }
}
