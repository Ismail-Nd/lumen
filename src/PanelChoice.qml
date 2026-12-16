import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T

Item {
    id: control
    property string label
    required property var choices
    property int current: 0
    signal chosen(int index)
    width: parent.width
    implicitHeight: ui.row

    PanelText {
        id: caption
        anchors.left: parent.left
        anchors.leftMargin: ui.s6 - ui.s3
        anchors.verticalCenter: parent.verticalCenter
        width: control.label ? 96 : 0
        text: control.label
        color: ui.textMuted
    }
    T.ComboBox {
        id: combo
        anchors.left: caption.right
        anchors.right: parent.right
        anchors.rightMargin: ui.s6 - ui.s3
        anchors.verticalCenter: parent.verticalCenter
        height: ui.rowCompact
        model: control.choices
        currentIndex: control.current
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        Keys.onShortcutOverride: event => {
            if (event.modifiers === Qt.NoModifier && [Qt.Key_Up, Qt.Key_Down, Qt.Key_Enter, Qt.Key_Return, Qt.Key_Space].includes(event.key))
                event.accepted = true
        }
        Accessible.name: control.label
        leftPadding: ui.s4
        rightPadding: ui.s7
        onActivated: index => control.chosen(index)
        background: Rectangle {
            radius: ui.radius
            color: combo.down ? ui.fillPressed : combo.hovered ? ui.fillHover : ui.fillRest
            border.width: combo.visualFocus ? 1 : 0
            border.color: ui.accent
        }
        contentItem: PanelText { text: combo.displayText }
        indicator: Glyph {
            name: "chevron-down"
            color: ui.text
            opacity: ui.icon.a
            size: ui.s5
            anchors.right: parent.right
            anchors.rightMargin: ui.s4
            anchors.verticalCenter: parent.verticalCenter
        }
        delegate: PanelRow {
            required property int index
            required property string modelData
            width: combo.popup.availableWidth
            text: modelData
            selected: index === combo.currentIndex
            outlined: index === combo.highlightedIndex
        }
        popup: T.Popup {
            y: combo.height + ui.s1
            width: combo.width
            height: Math.min(options.contentHeight + 2 * padding, win.height - ui.s8, 280)
            margins: ui.s3
            padding: ui.s3
            focus: true
            background: Rectangle {
                color: ui.surfaceRaised
                radius: ui.radius
                border.color: ui.border
            }
            contentItem: ListView {
                id: options
                clip: true
                spacing: ui.s1
                model: combo.popup.visible ? combo.delegateModel : null
                currentIndex: combo.highlightedIndex
                boundsBehavior: Flickable.StopAtBounds
                ScrollIndicator.vertical: PanelIndicator {}
                LayoutMirroring.enabled: win.rightToLeft
                LayoutMirroring.childrenInherit: true
            }
        }
    }
}
