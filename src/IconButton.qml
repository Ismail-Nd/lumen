import QtQuick
import QtQuick.Controls

// The 28px chrome button (design.md §3.5, §5 hover states): `icon` ink at
// rest, full ink with a fillRest plate on hover, fillPressed when pressed.
// `active` marks a toggle that is on with a 2px accent dot under the icon.
// Built on Control rather than AbstractButton, whose own `icon` property is
// final and can't take the Lucide name.
Control {
    id: control
    property string icon
    property string tip
    property bool active: false
    property int iconSize: ui.iconSize
    property color tint: (control.hovered || control.active) ? ui.text : ui.icon
    property bool filled: false
    readonly property bool down: tap.pressed
    signal clicked()
    signal doubleClicked()

    implicitWidth: ui.iconButton
    implicitHeight: ui.iconButton
    focusPolicy: Qt.NoFocus
    hoverEnabled: true

    background: Rectangle {
        radius: ui.radius
        color: control.down ? ui.fillPressed : control.hovered ? ui.fillRest : "transparent"
    }

    contentItem: Item {
        Glyph {
            anchors.centerIn: parent
            name: control.icon
            size: control.iconSize
            color: control.enabled ? control.tint : ui.textDisabled
            fill: control.filled ? color : "transparent"
        }
        Rectangle {
            visible: control.active
            width: 4
            height: 2
            radius: 1
            color: ui.accent
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 1
        }
    }

    MouseArea {
        id: tap
        anchors.fill: parent
        enabled: control.enabled
        onClicked: control.clicked()
        onDoubleClicked: control.doubleClicked()
    }

    ToolTip.visible: hovered && tip !== ""
    ToolTip.delay: 400
    ToolTip.text: tip
}
