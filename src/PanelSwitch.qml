import QtQuick

PanelRow {
    id: control
    property bool on: false
    signal changed(bool value)
    reserve: ui.s8
    onClicked: changed(!on)

    Rectangle {
        anchors.verticalCenter: parent.verticalCenter
        anchors.right: parent.right
        anchors.rightMargin: ui.s6 - ui.s3
        width: ui.row
        height: ui.s6
        radius: ui.radius
        color: ui.fillHover
        PrismFill {
            anchors.fill: parent
            radius: parent.radius
            opacity: control.on ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: 120 } }
        }
        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            anchors.left: parent.left
            anchors.leftMargin: control.on ? parent.width - width - ui.s1 : ui.s1
            width: ui.s5
            height: width
            radius: width / 2
            color: control.on ? (ui.eclipse ? "#ffffff" : ui.onAccent) : ui.textMuted
        }
    }
}
