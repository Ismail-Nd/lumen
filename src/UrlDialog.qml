import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

CmdSheet {
    id: dialog
    height: body.implicitHeight + 2 * padding

    function validUrl(url) {
        return /^(https?|rtmps?|rtsps?|rtp|udp|srt|ftp|mms|smb):\/\/[^\s/]+\S*$/i.test(url.trim())
    }

    function play() {
        const url = input.text.trim()
        if (!validUrl(url))
            return
        close()
        win.openFiles([url], false)
    }

    onOpened: {
        input.clear()
        input.paste()
        input.text = validUrl(input.text) ? input.text.trim() : ""
        input.forceActiveFocus()
        input.selectAll()
    }
    onClosed: input.clear()

    component DialogButton: AbstractButton {
        id: button
        property bool primary: false
        implicitWidth: caption.implicitWidth + ui.s7
        implicitHeight: ui.rowCompact
        hoverEnabled: true
        contentItem: Text {
            id: caption
            text: button.text
            font.family: ui.font
            font.pixelSize: ui.small
            color: !button.enabled ? ui.textDisabled : button.primary ? ui.onAccent : ui.text
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            radius: ui.radius
            color: button.primary && button.enabled ? ui.accent
                 : button.down ? ui.fillPressed : button.hovered ? ui.fillHover : ui.fillRest
            opacity: button.down ? 0.8 : button.hovered ? 0.9 : 1
            border.color: button.visualFocus ? ui.text : "transparent"
        }
        Keys.onReturnPressed: click()
        Keys.onEnterPressed: click()
    }

    contentItem: ColumnLayout {
        id: body
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: ui.barHeight
            Layout.leftMargin: ui.s6
            Layout.rightMargin: ui.s4
            spacing: ui.s4
            CmdGlyph { name: "link" }
            Text {
                Layout.fillWidth: true
                text: qsTr("Open URL")
                font.family: ui.font
                font.pixelSize: ui.title
                font.weight: Font.Medium
                color: ui.text
            }
            IconButton { icon: "x"; tint: ui.text; opacity: hovered ? 1 : ui.icon.a; tip: qsTr("Close (Esc)"); onClicked: dialog.close() }
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.leftMargin: ui.s6
            Layout.rightMargin: ui.s6
            Layout.preferredHeight: ui.s8
            color: ui.bg
            border.color: input.activeFocus ? ui.accent : ui.border
            radius: ui.radius
            CmdField {
                id: input
                anchors.fill: parent
                anchors.leftMargin: ui.s4
                anchors.rightMargin: ui.s4
                font.pixelSize: ui.body
                hint: qsTr("Paste a video or stream URL…")
                onAccepted: dialog.play()
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: ui.s6
            spacing: ui.s4
            Text {
                Layout.fillWidth: true
                font.family: ui.font
                font.pixelSize: ui.caption
                color: ui.textMuted
                elide: Text.ElideRight
                text: input.text && !dialog.validUrl(input.text)
                      ? qsTr("Enter a full URL, including the protocol.") : qsTr("Direct links, streams and YouTube")
            }
            DialogButton { text: qsTr("Cancel"); onClicked: dialog.close() }
            DialogButton {
                primary: true
                text: qsTr("Play")
                enabled: dialog.validUrl(input.text)
                onClicked: dialog.play()
            }
        }
    }
}
