import QtQuick

Item {
    id: control
    property string label
    property list<string> choices
    property int current: 0
    signal chosen(int index)
    width: parent.width
    implicitHeight: ui.row

    PanelText {
        anchors.left: parent.left
        anchors.leftMargin: ui.s6 - ui.s3
        anchors.verticalCenter: parent.verticalCenter
        width: control.label ? 84 : 0
        text: control.label
        color: ui.textMuted
        id: caption
    }
    Rectangle {
        anchors.left: caption.right
        anchors.right: parent.right
        anchors.rightMargin: ui.s6 - ui.s3
        anchors.verticalCenter: parent.verticalCenter
        height: ui.rowCompact
        radius: ui.radius
        color: ui.fillRest
        Row {
            anchors.fill: parent
            Repeater {
                model: control.choices
                PanelButton {
                    id: option
                    required property int index
                    required property string modelData
                    width: parent.width / control.choices.length
                    text: modelData
                    onClicked: control.chosen(index)
                    ink: index === control.current ? ui.buttonInk : option.hovered ? ui.text : ui.textMuted
                    background: Rectangle {
                        radius: ui.radius
                        color: option.down ? ui.buttonPressed : option.index === control.current ? ui.buttonHover
                                           : option.hovered ? ui.fillRest : "transparent"
                        border.width: option.visualFocus || option.index === control.current ? 1 : 0
                        border.color: option.visualFocus ? ui.accent : ui.buttonBorder
                    }
                }
            }
        }
    }
}
