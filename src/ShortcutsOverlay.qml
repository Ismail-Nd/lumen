import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

CmdSheet {
    id: sheet
    width: Math.min(720, win.width - ui.s8)
    readonly property int maxRows: Math.floor((win.height * 0.8 - ui.barHeight - ui.s6 - 3) / ui.rowCompact)
    height: Math.min(maxRows * ui.rowCompact + ui.barHeight + ui.s6 + 3, sections.implicitHeight + ui.barHeight + ui.s8 + 3)
    readonly property int columnCount: width >= 700 ? 3 : 2
    readonly property var columns: visible ? groupActions(filter.text.trim().toLowerCase()) : []
    onOpened: {
        filter.clear()
        filter.forceActiveFocus()
        scroll.contentY = 0
    }

    function groupActions(term) {
        const groups = new Map()
        const columns = []
        const shortNames = {
            "open-folder": qsTr("Folder…"), "palette": qsTr("Palette"), "shortcuts": qsTr("Shortcuts"),
            "panel-video": qsTr("Video"), "panel-audio": qsTr("Audio")
        }
        // Keep related groups together. A single range describes the ten
        // percentage keys unless the user is searching for an individual one.
        const exact = term.includes("+") && actions.list.some(item => item.labels.some(k => k.toLowerCase() === term))
        for (const item of actions.list) {
            if (exact && !item.labels.some(k => k.toLowerCase() === term)) continue
            if (!item.keys) continue
            if (term && !(item.title + " " + item.keys + " " + item.category + " " + item.sequences.join(" "))
                         .toLowerCase().includes(term)) continue
            if (!groups.has(item.category)) groups.set(item.category, [])
            const group = groups.get(item.category)
            if (!term && /^seek-\d+$/.test(item.id)) {
                if (item.id === "seek-0") group.push({title: qsTr("Seek 0–90%"), labels: ["0–9"]})
            } else if (!term && item.summary !== undefined) {
                if (item.summary) group.push(item.summary)
            } else {
                group.push({title: shortNames[item.id] || item.title, labels: item.labels})
            }
        }
        const layout = columnCount === 3
            ? [["play-pause", "open-file", "screenshot"], ["seek-back", "palette"], ["volume-up", "fullscreen"]]
            : [["play-pause", "open-file", "seek-back"], ["volume-up", "screenshot", "fullscreen", "palette"]]
        for (const ids of layout) {
            const column = []
            for (const id of ids) {
                const category = actions.lookup(id).category
                if (groups.has(category)) column.push({category, items: groups.get(category)})
            }
            if (column.length) columns.push(column)
        }
        return columns
    }

    contentItem: Item {
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true
        RowLayout {
            id: header
            width: parent.width
            height: ui.barHeight
            spacing: ui.s4
            CmdGlyph { Layout.leftMargin: ui.s6; name: "keyboard" }
            Text {
                Layout.fillWidth: true
                elide: Text.ElideRight
                font.family: ui.font
                font.pixelSize: ui.title
                font.weight: Font.Medium
                text: qsTr("Keyboard shortcuts")
                color: ui.text
            }
            Rectangle {
                Layout.preferredWidth: header.width / 3
                Layout.preferredHeight: ui.field
                color: ui.stripe
                radius: ui.radius
                border.color: ui.border
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: ui.s4
                    anchors.rightMargin: ui.s4
                    spacing: ui.s3
                    CmdGlyph { name: "search"; size: 14 }
                    CmdField {
                        id: filter
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        font.pixelSize: ui.body
                        hint: qsTr("Filter shortcuts…")
                        Keys.onEscapePressed: sheet.close()
                        Keys.onPressed: event => {
                            if (![Qt.Key_PageUp, Qt.Key_PageDown, Qt.Key_Up, Qt.Key_Down].includes(event.key))
                                return
                            const step = [Qt.Key_Up, Qt.Key_Down].includes(event.key) ? ui.rowCompact : scroll.height
                            const delta = [Qt.Key_Up, Qt.Key_PageUp].includes(event.key) ? -step : step
                            scroll.contentY = Math.max(0, Math.min(scroll.contentHeight - scroll.height, scroll.contentY + delta))
                            event.accepted = true
                        }
                        onTextChanged: scroll.contentY = 0
                    }
                }
            }
            IconButton {
                Layout.rightMargin: ui.s3
                icon: "x"
                tint: ui.text
                opacity: hovered ? 1 : ui.icon.a
                tip: qsTr("Close (Esc)")
                onClicked: sheet.close()
            }
        }
        Rectangle { anchors.top: header.bottom; width: parent.width; height: 1; color: ui.hairline }
        Flickable {
            id: scroll
            anchors.fill: parent
            anchors.topMargin: ui.barHeight + 1
            clip: true
            contentWidth: width
            contentHeight: sections.implicitHeight + ui.s8
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AsNeeded
                active: true
                x: win.rightToLeft ? 0 : scroll.width - width
                width: ui.s3
                contentItem: Rectangle { color: ui.fillPressed; radius: ui.radius }
                background: Item {}
            }
            Row {
                id: sections
                x: ui.s6
                y: ui.s6
                width: scroll.width - ui.s8
                spacing: ui.s6
                Repeater {
                    model: sheet.columns
                    Column {
                        id: column
                        required property var modelData
                        width: (sections.width + sections.spacing) / Math.min(sheet.columnCount, sheet.columns.length || 1)
                               - sections.spacing
                        spacing: ui.s7
                        Repeater {
                            model: column.modelData
                            Column {
                                id: group
                                required property var modelData
                                width: column.width
                                Text {
                                    width: parent.width
                                    height: ui.rowCompact
                                    elide: Text.ElideRight
                                    color: ui.sectionLabel
                                    font.family: ui.font
                                    font.pixelSize: ui.caption
                                    font.weight: Font.Medium
                                    font.capitalization: Font.AllUppercase
                                    text: group.modelData.category
                                }
                                Repeater {
                                    model: group.modelData.items
                                    RowLayout {
                                        id: line
                                        required property var modelData
                                        width: group.width
                                        height: Math.max(ui.rowCompact, caption.implicitHeight + ui.s2)
                                        spacing: ui.s2
                                        Text {
                                            id: caption
                                            Layout.fillWidth: true
                                            Layout.minimumWidth: 0
                                            font.family: ui.font
                                            font.pixelSize: ui.body
                                            text: line.modelData.title
                                            color: ui.text
                                            wrapMode: Text.Wrap
                                        }
                                        Repeater {
                                            model: line.modelData.labels
                                            CmdKey {
                                                required property string modelData
                                                label: modelData
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                Text {
                    visible: !sheet.columns.length
                    font.family: ui.font
                    font.pixelSize: ui.body
                    color: ui.textMuted
                    text: qsTr("No matching shortcuts")
                }
            }
        }
    }
}
