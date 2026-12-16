import QtQuick

// Mute button plus a 72px volume slider (design.md §4.3, §5). 0–100 across
// the track; past 100 (Shift-drag, or already boosted) the scale becomes
// 0–200 and the boost shows in accent. The knob appears on hover; the
// wheel steps 5.
Row {
    id: volume
    property bool showSlider: true
    readonly property real level: player.volume
    readonly property bool silent: player.muted || level <= 0

    spacing: ui.s1

    function setVolume(v, osd) {
        v = Math.round(Math.max(0, Math.min(200, v)))
        player.volume = v
        if (player.muted && v > 0)
            player.muted = false
        if (osd)
            win.showOsd(v === 0 ? "volume-x" : v < 34 ? "volume" : v < 67 ? "volume-1" : "volume-2",
                        qsTr("Volume %1%").arg(v), v / (v > 100 ? 200 : 100))
    }

    IconButton {
        id: muteButton
        anchors.verticalCenter: parent.verticalCenter
        icon: volume.silent ? "volume-x" : volume.level < 34 ? "volume" : volume.level < 67 ? "volume-1" : "volume-2"
        tip: player.muted ? qsTr("Unmute (M)") : qsTr("Mute (M)")
        onClicked: {
            player.muted = !player.muted
            win.showOsd(player.muted ? "volume-x" : "volume-2",
                        player.muted ? qsTr("Muted") : qsTr("Volume %1%").arg(Math.round(player.volume)))
        }
        WheelHandler {
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            onWheel: e => volume.setVolume(player.volume + (e.angleDelta.y > 0 ? 5 : -5), true)
        }
    }

    Item {
        id: slider
        visible: volume.showSlider
        anchors.verticalCenter: parent.verticalCenter
        width: 72 + 10
        height: ui.iconButton

        // Scale: 0–100, or 0–200 while boosting.
        property bool boost: false
        readonly property real maxValue: boost || volume.level > 100 ? 200 : 100
        readonly property real trackW: 72
        readonly property real valueX: Math.min(1, volume.level / maxValue) * trackW
        readonly property real hundredX: 100 / maxValue * trackW
        readonly property bool active: area.containsMouse || area.pressed

        Item {
            id: track
            x: 5
            width: slider.trackW
            height: 3
            anchors.verticalCenter: parent.verticalCenter

            Rectangle {
                anchors.fill: parent
                radius: 1.5
                color: ui.fillHover
            }
            Rectangle {
                width: Math.min(slider.valueX, slider.hundredX)
                height: parent.height
                radius: 1.5
                color: volume.silent ? ui.icon : ui.text
            }
            Rectangle {
                visible: slider.valueX > slider.hundredX
                x: slider.hundredX
                width: slider.valueX - slider.hundredX
                height: parent.height
                radius: 1.5
                color: volume.silent ? ui.icon : ui.accent
            }
            Rectangle {
                // The 100% mark while the scale reaches 200.
                visible: slider.maxValue > 100
                x: slider.hundredX - 0.5
                y: -2
                width: 1
                height: 7
                color: ui.textMuted
            }
            Rectangle {
                visible: slider.active
                x: slider.valueX - 5
                anchors.verticalCenter: parent.verticalCenter
                width: 10
                height: 10
                radius: 5
                color: theme.light ? "white" : ui.text
                border.width: theme.light ? 1 : 0
                border.color: ui.border
            }
        }

        MouseArea {
            id: area
            anchors.fill: parent
            hoverEnabled: true
            preventStealing: true
            property bool held: false
            function valueAt(x) { return (x - track.x) / slider.trackW * slider.maxValue }
            onPressed: m => {
                held = true
                win.chromeHolds += 1
                slider.boost = (m.modifiers & Qt.ShiftModifier) || volume.level > 100
                volume.setVolume(valueAt(m.x), false)
            }
            onPositionChanged: m => {
                if (!pressed)
                    return
                if (m.modifiers & Qt.ShiftModifier)
                    slider.boost = true
                volume.setVolume(Math.min(slider.maxValue, valueAt(m.x)), false)
            }
            onReleased: done()
            onCanceled: done()
            function done() {
                slider.boost = false
                if (held) {
                    held = false
                    win.chromeHolds = Math.max(0, win.chromeHolds - 1)
                }
            }
            onWheel: w => {
                const step = w.angleDelta.y > 0 ? 5 : w.angleDelta.y < 0 ? -5 : 0
                if (step === 0)
                    return
                const v = player.volume + step
                // The wheel stays within 0–100 unless already boosted.
                volume.setVolume(player.volume > 100 ? v : Math.min(100, v), true)
            }
        }
    }
}
