import QtQuick

IconButton {
    id: button
    property bool highlighted: false
    focusPolicy: Qt.StrongFocus
    Keys.onShortcutOverride: event => {
        if (event.modifiers === Qt.NoModifier && [Qt.Key_Enter, Qt.Key_Return, Qt.Key_Space].includes(event.key))
            event.accepted = true
    }
    Accessible.name: tip
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()
    Keys.onSpacePressed: clicked()
    // Apply alpha in Qt Quick. SVG renderers disagree on #AARRGGBB.
    contentItem: Item {
        Glyph {
            anchors.centerIn: parent
            name: button.icon
            size: button.iconSize
            color: ui.text
            opacity: !button.enabled ? ui.textDisabled.a
                    : button.hovered || button.active || button.highlighted || button.visualFocus ? 1 : ui.icon.a
        }
        Rectangle {
            visible: button.active
            anchors.bottom: parent.bottom
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottomMargin: 1
            width: ui.s2
            height: ui.s1
            color: ui.accent
        }
    }
}
