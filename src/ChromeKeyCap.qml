import QtQuick

// A key cap (design.md §3.5): 16 high, min 16 wide, caption type on ink(0.08).
Rectangle {
    id: cap
    property string text
    property color ink: ui.textMuted

    implicitWidth: Math.max(16, label.implicitWidth + 8)
    implicitHeight: 16
    radius: Math.min(ui.radius, 3)
    color: ui.fillRest

    Text {
        id: label
        anchors.centerIn: parent
        text: cap.text
        color: cap.ink
        font.family: ui.font
        font.pixelSize: ui.caption
    }
}
