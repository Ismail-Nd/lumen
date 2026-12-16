import QtQuick
import QtQuick.Templates as T

T.AbstractButton {
    id: button
    implicitHeight: ui.rowCompact
    implicitWidth: label.implicitWidth + 2 * ui.s4
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Keys.onShortcutOverride: event => {
        if (event.modifiers === Qt.NoModifier && [Qt.Key_Enter, Qt.Key_Return, Qt.Key_Space].includes(event.key))
            event.accepted = true
    }
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()
    background: Rectangle {
        color: button.down ? ui.fillPressed : button.hovered ? ui.fillRest : "transparent"
        radius: ui.radius
        border.width: button.visualFocus ? 1 : 0
        border.color: ui.accent
    }
    contentItem: PanelText {
        id: label
        horizontalAlignment: Text.AlignHCenter
        text: button.text
        color: button.enabled ? ui.text : ui.textDisabled
    }
}
