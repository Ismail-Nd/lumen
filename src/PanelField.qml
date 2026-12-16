import QtQuick

Rectangle {
    id: control
    property string hint
    property alias text: input.text
    property int reserve: 0
    property alias editor: input
    signal submitted(string value)
    function edit() { input.forceActiveFocus(); input.selectAll() }
    width: parent.width
    implicitHeight: ui.field
    radius: ui.radius
    color: ui.stripe
    border.color: input.activeFocus ? ui.accent : ui.border

    TextInput {
        id: input
        anchors.fill: parent
        anchors.leftMargin: ui.s6 - ui.s3
        anchors.rightMargin: ui.s6 - ui.s3 + control.reserve
        verticalAlignment: TextInput.AlignVCenter
        font.family: ui.font
        font.pixelSize: ui.small
        color: ui.text
        selectionColor: ui.selection
        selectedTextColor: ui.text
        selectByMouse: true
        clip: true
        Accessible.name: control.hint
        onAccepted: control.submitted(text.trim())
    }
    PanelText {
        anchors.fill: input
        visible: !input.text && !input.activeFocus
        text: control.hint
        color: ui.textMuted
    }
}
