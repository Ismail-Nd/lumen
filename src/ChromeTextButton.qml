import QtQuick
import QtQuick.Controls

// The 24px text button (design.md §3.5, §5): fillRest → fillHover → fillPressed,
// or a ghost with no plate at rest. An optional key cap sits after the label.
AbstractButton {
    id: control
    property string keys
    property string tip
    property bool ghost: false
    property bool mono: false
    property int fontSize: ui.small
    property color ink: control.ghost && !control.hovered ? ui.textMuted : ui.text

    implicitHeight: 24
    implicitWidth: content.implicitWidth + (ghost ? 16 : 24)
    focusPolicy: Qt.NoFocus
    hoverEnabled: true

    background: Rectangle {
        radius: ui.radius
        color: control.down ? ui.fillPressed
             : control.hovered ? (control.ghost ? ui.fillRest : ui.fillHover)
             : control.ghost ? "transparent" : ui.fillRest
    }

    contentItem: Item {
        implicitWidth: content.implicitWidth
        Row {
            id: content
            anchors.centerIn: parent
            spacing: ui.s4
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: control.text
                color: control.enabled ? control.ink : ui.textDisabled
                font.family: ui.font
                font.pixelSize: control.fontSize
                font.features: control.mono ? { "tnum": 1 } : {}
            }
            ChromeKeyCap {
                anchors.verticalCenter: parent.verticalCenter
                visible: control.keys !== ""
                text: control.keys
            }
        }
    }

    ToolTip.visible: hovered && tip !== ""
    ToolTip.delay: 400
    ToolTip.text: tip
}
