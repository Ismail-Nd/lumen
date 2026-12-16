import QtQuick

Rectangle {
    id: cap
    required property string label
    implicitWidth: Math.max(ui.s6, keyText.implicitWidth + ui.s4)
    implicitHeight: ui.s6
    color: ui.fillRest
    radius: ui.radius
    Text {
        id: keyText
        anchors.centerIn: parent
        font.family: ui.font
        font.pixelSize: ui.caption
        text: cap.label
        color: ui.text
    }
}
