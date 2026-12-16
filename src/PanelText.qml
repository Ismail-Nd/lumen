import QtQuick

Text {
    textFormat: Text.PlainText
    font.family: ui.font
    font.pixelSize: ui.small
    font.features: ({ "tnum": 1 })
    verticalAlignment: Text.AlignVCenter
    elide: Text.ElideRight
    color: ui.text
}
