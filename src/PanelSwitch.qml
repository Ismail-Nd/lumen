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
        color: control.on ? ui.accent : ui.fillHover
        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            anchors.left: parent.left
            anchors.leftMargin: control.on ? parent.width - width - ui.s1 : ui.s1
            width: ui.s5
            height: width
            radius: width / 2
            color: control.on ? ui.onAccent : ui.textMuted
        }
    }
}
