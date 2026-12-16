import QtQuick

PanelText {
    width: parent.width
    leftPadding: ui.s6 - ui.s3
    topPadding: ui.s6 - ui.s1
    bottomPadding: ui.s2
    font.capitalization: Font.AllUppercase
    font.pixelSize: ui.caption
    font.weight: Font.Medium
    font.letterSpacing: 0.5
    color: ui.sectionLabel
}
