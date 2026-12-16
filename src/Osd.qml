import QtQuick

// The OSD toast (design.md §4.6): 32px glass card with a 16px icon, small
// text and an optional 96×3 value bar. Fades and rises in, stays 1.2 s
// (2 s for plain messages), fades out; a new toast while one is up only
// swaps its contents.
Item {
    id: osd
    property string icon: ""
    property string text: ""
    property real value: -1
    property real reveal: 0
    readonly property bool up: hideTimer.running || (revealAnim.running && revealAnim.to === 1)

    width: card.width
    height: ui.toastHeight
    opacity: reveal
    visible: reveal > 0
    transform: Translate { y: (1 - osd.reveal) * ui.rise }

    function show(iconName, message, amount) {
        icon = iconName || ""
        text = message || ""
        value = amount === undefined || amount === null ? -1 : amount
        hideTimer.interval = value >= 0 ? 1200 : 2000
        if (!up) {
            revealAnim.stop()
            revealAnim.to = 1
            revealAnim.duration = ui.enter
            revealAnim.start()
        }
        hideTimer.restart()
    }

    NumberAnimation {
        id: revealAnim
        target: osd
        property: "reveal"
        easing.type: Easing.Bezier
        easing.bezierCurve: ui.easeOut
    }
    Timer {
        id: hideTimer
        onTriggered: {
            revealAnim.stop()
            revealAnim.to = 0
            revealAnim.duration = ui.exit
            revealAnim.start()
        }
    }

    ChromeShadow { anchors.fill: card }

    Rectangle {
        id: card
        width: Math.min(row.implicitWidth + ui.s5 * 2, 480)
        height: ui.toastHeight
        radius: ui.radius
        color: ui.glass
        border.width: 1
        border.color: ui.border

        Row {
            id: row
            anchors.left: parent.left
            anchors.leftMargin: ui.s5
            anchors.verticalCenter: parent.verticalCenter
            spacing: ui.s4

            Glyph {
                visible: osd.icon !== ""
                anchors.verticalCenter: parent.verticalCenter
                name: osd.icon
                color: ui.text
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, 480 - ui.s5 * 2 - 24 - (bar.visible ? 96 + ui.s5 : 0))
                text: osd.text
                elide: Text.ElideRight
                color: ui.text
                font.family: ui.font
                font.pixelSize: ui.small
                font.features: { "tnum": 1 }
            }
            Item {
                id: bar
                visible: osd.value >= 0
                width: 96 + ui.s1
                height: 3
                anchors.verticalCenter: parent.verticalCenter
                Rectangle {
                    x: ui.s1
                    width: 96
                    height: 3
                    radius: 1.5
                    color: ui.fillHover
                    Rectangle {
                        width: Math.max(0, Math.min(1, osd.value)) * parent.width
                        height: 3
                        radius: 1.5
                        color: ui.text
                    }
                }
            }
        }
    }
}
