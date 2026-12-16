import QtQuick

TextInput {
    id: field
    required property string hint
    clip: true
    selectByMouse: true
    color: ui.text
    selectionColor: ui.selection
    selectedTextColor: ui.text
    font.family: ui.font
    font.pixelSize: ui.title
    verticalAlignment: TextInput.AlignVCenter
    Accessible.name: hint
    Text {
        visible: !field.text && !field.preeditText
        anchors.fill: parent
        verticalAlignment: Text.AlignVCenter
        font: field.font
        color: ui.textMuted
        text: field.hint
        elide: Text.ElideRight
    }
}
