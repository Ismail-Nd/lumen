import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

MenuItem {
    id: control
    property string command: ""
    readonly property var entry: command ? actions.lookup(command) : null
    property string glyph: entry ? entry.icon : subMenu ? subMenu.icon.name : ""
    property bool selected: false
    text: entry ? entry.title : ""
    implicitHeight: ui.row
    padding: 0
    horizontalPadding: ui.s4
    hoverEnabled: true
    arrow: null
    indicator: null
    onTriggered: if (command) actions.run(command)
    onHoveredChanged: {
        if (hovered && enabled && subMenu && !subMenu.visible)
            subMenu.open()
    }
    Keys.onEscapePressed: if (menu) menu.dismiss()
    background: Rectangle {
        radius: ui.radius
        color: control.down ? ui.fillPressed : control.highlighted || control.hovered ? ui.fillRest : "transparent"
    }
    contentItem: RowLayout {
        spacing: ui.s4
        CmdGlyph {
            name: control.selected ? "check" : control.glyph
            ink: control.selected ? ui.accent : control.highlighted ? ui.text : ui.icon
        }
        Text {
            Layout.fillWidth: true
            font.family: ui.font
            font.pixelSize: ui.body
            elide: Text.ElideRight
            textFormat: Text.PlainText
            text: control.text
            color: control.enabled ? ui.text : ui.textDisabled
        }
        Text {
            visible: !!text
            text: control.entry?.labels[0] || ""
            font.family: ui.font
            font.pixelSize: ui.caption
            color: ui.textMuted
        }
        CmdGlyph {
            visible: !!control.subMenu
            name: win.rightToLeft ? "chevron-left" : "chevron-right"
            size: ui.small
        }
    }
}
