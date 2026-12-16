import QtQuick

Item {
    id: option
    required property string name
    required property string label
    property string hint
    property string separator: ","
    readonly property var value: player.props[name]
    width: parent.width
    implicitHeight: ui.row
    Component.onCompleted: player.observe(name)

    PanelText {
        id: caption
        anchors.left: parent.left
        anchors.leftMargin: ui.s6 - ui.s3
        anchors.verticalCenter: parent.verticalCenter
        width: 96
        text: option.label
        color: ui.textMuted
    }
    PanelField {
        anchors.left: caption.right
        anchors.right: parent.right
        anchors.rightMargin: ui.s6 - ui.s3
        hint: option.hint
        text: Array.isArray(option.value) ? option.value.join(option.separator) : String(option.value ?? "")
        editor.onEditingFinished: {
            const existing = Array.isArray(option.value) ? option.value.join(option.separator) : String(option.value ?? "")
            if (existing !== text.trim())
                player.set(option.name, text.trim())
        }
        onSubmitted: option.forceActiveFocus()
    }
}
