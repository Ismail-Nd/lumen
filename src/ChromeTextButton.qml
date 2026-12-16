import QtQuick
import QtQuick.Controls

// The 24px text button (design.md §3.5, §5). Three tones:
//   tint     (default) a plate tinted with the look's accent, edged in it;
//   primary  filled with the accent, or the prism in Eclipse;
//   ghost    no plate at rest, a neutral one on hover.
// An optional key cap sits after the label.
AbstractButton {
    id: control
    property string keys
    property string tip
    property bool ghost: false
    property bool primary: false
    property bool mono: false
    property int fontSize: ui.small
    property color ink: control.primary ? ui.onPrimary
        : control.ghost ? (control.hovered ? ui.text : ui.textMuted)
        : ui.buttonInk

    implicitHeight: 24
    implicitWidth: content.implicitWidth + (ghost ? 16 : 24)
    focusPolicy: Qt.NoFocus
    hoverEnabled: true

    background: Rectangle {
        radius: ui.radius
        color: control.ghost
            ? (control.down ? ui.fillPressed : control.hovered ? ui.fillRest : "transparent")
            : (control.down ? ui.buttonPressed : control.hovered ? ui.buttonHover : ui.buttonRest)
        border.width: control.ghost || control.primary ? 0 : 1
        border.color: ui.buttonBorder

        Rectangle {
            // The primary fill, brightened on hover and dimmed when pressed.
            visible: control.primary
            anchors.fill: parent
            radius: parent.radius
            opacity: control.down ? 0.82 : 1
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: ui.primaryStart }
                GradientStop { position: 0.55; color: ui.primaryMid }
                GradientStop { position: 1.0; color: ui.primaryEnd }
            }
            Rectangle {
                anchors.fill: parent
                radius: parent.radius
                color: Qt.rgba(1, 1, 1, control.hovered && !control.down ? 0.12 : 0)
            }
        }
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
                font.weight: control.primary ? Font.Medium : Font.Normal
                font.features: control.mono ? { "tnum": 1 } : {}
            }
            ChromeKeyCap {
                anchors.verticalCenter: parent.verticalCenter
                visible: control.keys !== ""
                text: control.keys
                // On a colored button the shortcut is a quiet hint, no cap.
                ink: control.primary ? ui.alpha(ui.onPrimary, 0.62) : control.ghost ? ui.textMuted : ui.alpha(ui.buttonInk, 0.55)
                color: control.ghost ? ui.fillRest : "transparent"
            }
        }
    }

    ToolTip.visible: hovered && tip !== ""
    ToolTip.delay: 400
    ToolTip.text: tip
}
