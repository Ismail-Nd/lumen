import QtQuick
import QtQuick.Templates as T

T.AbstractButton {
    id: button
    property color ink: ui.buttonInk
    // In a Column it lines up with the row labels; Rows place it themselves.
    x: ui.s6 - ui.s3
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
        color: button.down ? ui.buttonPressed : button.hovered ? ui.buttonHover : ui.buttonRest
        radius: ui.radius
        border.width: 1
        border.color: button.visualFocus ? ui.accent : ui.buttonBorder
    }
    contentItem: PanelText {
        id: label
        horizontalAlignment: Text.AlignHCenter
        text: button.text
        color: button.enabled ? button.ink : ui.textDisabled
    }
}
