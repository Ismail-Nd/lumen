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
    property color tint: overVideo ? ((control.hovered || control.active) ? "white" : Qt.rgba(1, 1, 1, 0.75))
                                   : ((control.hovered || control.active) ? ui.text : ui.icon)
    property bool filled: false
    // Sits straight on video rather than on themed chrome: white ink and a
    // white plate, whatever the theme, so it reads on any picture.
    property bool overVideo: false
    readonly property bool down: tap.pressed
    signal clicked()
    signal doubleClicked()

    implicitWidth: ui.iconButton
    implicitHeight: ui.iconButton
    focusPolicy: Qt.NoFocus
    hoverEnabled: true

    background: Rectangle {
        radius: ui.radius
        color: control.overVideo ? (control.down ? Qt.rgba(1, 1, 1, 0.22) : control.hovered ? Qt.rgba(1, 1, 1, 0.14) : "transparent")
                                 : (control.down ? ui.fillPressed : control.hovered ? ui.fillRest : "transparent")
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

    // Tooltips in the tokens' popover style (design.md §4.9): below the
    // button when it sits in the top half of the window, above otherwise.
    ToolTip {
        id: tooltip
        parent: control
        visible: control.hovered && control.tip !== ""
        delay: 400
        text: control.tip
        readonly property bool below: control.mapToItem(null, 0, 0).y < win.height / 2
        y: below ? control.height + ui.s2 : -implicitHeight - ui.s2
        padding: 0
        leftPadding: ui.s4
        rightPadding: ui.s4
        implicitHeight: 24
        contentItem: Text {
            text: tooltip.text
            color: ui.text
            font.family: ui.font
            font.pixelSize: ui.caption
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            color: ui.surfaceRaised
            border.color: ui.border
            radius: ui.radius
        }
        enter: null
        exit: null
    }
}
