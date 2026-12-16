import QtQuick
import QtQuick.Templates as T

T.AbstractButton {
    id: row
    property bool selected: false
    property bool radio: false
    property string detail
    property string trailing
    property int reserve: 0
    property bool outlined: visualFocus
    width: parent ? parent.width : 0
    implicitHeight: detail ? ui.rowTall : ui.row
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Keys.onShortcutOverride: event => {
        if (event.modifiers === Qt.NoModifier && [Qt.Key_Enter, Qt.Key_Return, Qt.Key_Space].includes(event.key))
            event.accepted = true
    }
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()

    background: Rectangle {
        radius: ui.radius
        color: row.selected ? ui.selection : row.down ? ui.fillPressed : row.hovered ? ui.fillRest : "transparent"
        border.width: row.outlined ? 1 : 0
        border.color: ui.accent
    }
    contentItem: Item {
        Glyph {
            visible: row.radio && row.selected
            anchors.left: parent.left
            anchors.leftMargin: ui.s6 - ui.s3
            anchors.verticalCenter: parent.verticalCenter
            name: "check"
            size: ui.s5
            color: ui.accent
        }
        Column {
            anchors.left: parent.left
            anchors.leftMargin: ui.s6 - ui.s3 + (row.radio ? ui.s5 + ui.s4 : 0)
            anchors.right: endText.left
            anchors.rightMargin: ui.s3
            anchors.verticalCenter: parent.verticalCenter
            PanelText {
                width: parent.width
                text: row.text
                font.pixelSize: ui.body
                font.weight: row.selected ? Font.Medium : Font.Normal
                color: row.enabled ? ui.text : ui.textDisabled
            }
            PanelText {
                visible: text !== ""
                width: parent.width
                text: row.detail
                color: ui.textMuted
                font.pixelSize: ui.caption
            }
        }
        PanelText {
            id: endText
            anchors.right: parent.right
            anchors.rightMargin: ui.s6 - ui.s3 + row.reserve
            anchors.verticalCenter: parent.verticalCenter
            text: row.trailing
            color: ui.textMuted
            font.pixelSize: ui.caption
        }
    }
}
