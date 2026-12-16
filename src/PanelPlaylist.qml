import QtQuick
import QtQuick.Controls
import QtQml.Models
import QtQuick.Templates as T

FocusScope {
    id: queue
    readonly property bool filtered: search.text.trim() !== ""
    property int dragTarget: -1
    property int dragSource: -1

    function handleKey(event) {
        if (event.modifiers === Qt.NoModifier
                && [Qt.Key_Up, Qt.Key_Down, Qt.Key_Enter, Qt.Key_Return, Qt.Key_Delete].includes(event.key))
            event.accepted = true
    }
    // Moving a row can destroy its delegate through the filter proxy.
    function finishDrag() {
        const to = dragTarget, from = dragSource
        dragTarget = dragSource = -1
        if (from >= 0 && to >= 0 && to !== from && typeof playlist.move === "function") {
            playlist.move(from, to)
            list.currentIndex = to
        }
    }
    function original(row) {
        return filtered ? results.mapToSource(results.index(row, 0)).row : row
    }
    function play(row) {
        if (row >= 0 && typeof playlist.playIndex === "function")
            playlist.playIndex(original(row))
    }
    function selectCurrent() {
        if (!filtered && playlist.currentIndex >= 0)
            list.currentIndex = playlist.currentIndex
    }
    Connections {
        target: playlist
        ignoreUnknownSignals: true
        function onCurrentIndexChanged() { queue.selectCurrent() }
    }
    Component.onCompleted: selectCurrent()

    PanelField {
        id: search
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: ui.s3
        hint: qsTr("Search playlist")
        reserve: text ? ui.s7 : 0
        onSubmitted: { list.forceActiveFocus(); queue.play(list.currentIndex) }
        onTextChanged: list.currentIndex = 0
        PanelIconButton {
            visible: search.text !== ""
            anchors.right: parent.right
            icon: "x"
            iconSize: ui.s5
            tip: qsTr("Clear search")
            onClicked: { search.text = ""; list.forceActiveFocus(); queue.selectCurrent() }
        }
    }
    SortFilterProxyModel {
        id: results
        model: playlist
        filters: RegExpFilter {
            roleName: "title"
            enabled: queue.filtered
            regExp: new RegExp(search.text.trim().replace(/[^a-zA-Z0-9 ]/g, "\\$&"), "i")
        }
    }

    ListView {
        id: list
        anchors.top: search.bottom
        anchors.bottom: summary.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: ui.s3
        focus: true
        clip: true
        spacing: ui.s1
        model: results
        boundsBehavior: Flickable.StopAtBounds
        highlightMoveDuration: 0
        ScrollIndicator.vertical: PanelIndicator {}
        Keys.onShortcutOverride: event => queue.handleKey(event)
        Keys.onReturnPressed: queue.play(currentIndex)
        Keys.onEnterPressed: queue.play(currentIndex)
        Keys.onDeletePressed: {
            if (currentIndex >= 0 && typeof playlist.remove === "function")
                playlist.remove(queue.original(currentIndex))
        }
        delegate: PanelRow {
            id: entry
            required property int index
            required property string title
            required property real duration
            required property bool current
            width: list.width
            height: ui.rowTall
            selected: ListView.isCurrentItem
            outlined: selected && list.activeFocus
            focusPolicy: Qt.NoFocus
            Accessible.name: title
            onClicked: { list.currentIndex = index; list.forceActiveFocus() }
            onDoubleClicked: queue.play(index)
            Keys.onShortcutOverride: event => queue.handleKey(event)
            Keys.onReturnPressed: queue.play(index)
            Keys.onEnterPressed: queue.play(index)

            contentItem: Item {
                PanelText {
                    anchors.left: parent.left
                    width: ui.s8
                    height: parent.height
                    horizontalAlignment: Text.AlignHCenter
                    visible: !entry.current
                    text: queue.original(entry.index) + 1
                    font.pixelSize: ui.caption
                    color: ui.textMuted
                }
                Glyph {
                    visible: entry.current
                    anchors.left: parent.left
                    anchors.leftMargin: ui.s6 - ui.s3
                    anchors.verticalCenter: parent.verticalCenter
                    name: "audio-lines"
                    color: ui.accent
                    size: ui.s5
                }
                PanelText {
                    anchors.left: parent.left
                    anchors.leftMargin: ui.s8
                    anchors.right: time.left
                    anchors.rightMargin: ui.s4
                    height: parent.height
                    text: entry.title
                    font.pixelSize: ui.body
                    font.weight: entry.current ? Font.Medium : Font.Normal
                }
                PanelText {
                    id: time
                    anchors.right: parent.right
                    anchors.rightMargin: handle.visible ? ui.s7 : ui.s6 - ui.s3
                    height: parent.height
                    font.pixelSize: ui.caption
                    text: entry.duration > 0 ? ui.time(entry.duration) : qsTr("—")
                    color: ui.textMuted
                }
                MouseArea {
                    id: handle
                    visible: !queue.filtered && (entry.hovered || pressed)
                    width: ui.s7
                    height: parent.height
                    anchors.right: parent.right
                    preventStealing: true
                    cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                    onPressed: {
                        list.forceActiveFocus()
                        list.currentIndex = entry.index
                        queue.dragSource = entry.index
                    }
                    onPositionChanged: mouse => {
                        if (!pressed) return
                        const point = mapToItem(list.contentItem, mouse.x, mouse.y)
                        const target = Math.floor((point.y - list.originY) / (ui.rowTall + list.spacing))
                        queue.dragTarget = Math.max(0, Math.min(list.count - 1, target))
                    }
                    onReleased: queue.finishDrag()
                    onCanceled: queue.dragTarget = queue.dragSource = -1
                    Glyph { anchors.centerIn: parent; name: "grip-vertical"; size: ui.s5; color: ui.text; opacity: ui.icon.a }
                    ToolTip.visible: containsMouse && !pressed
                    ToolTip.delay: 400
                    ToolTip.text: qsTr("Drag to reorder")
                    hoverEnabled: true
                }
                Rectangle {
                    visible: queue.dragTarget === entry.index && queue.dragSource !== entry.index
                    width: parent.width
                    height: ui.s1
                    y: entry.index > queue.dragSource ? parent.height - height : 0
                    color: ui.accent
                }
            }
        }
    }
    PanelText {
        visible: !list.count
        anchors.centerIn: list
        color: ui.textMuted
        text: queue.filtered ? qsTr("No matches") : qsTr("Your playlist is empty")
    }
    PanelText {
        id: summary
        anchors.left: parent.left
        anchors.leftMargin: ui.s6
        anchors.bottom: footer.top
        height: ui.rowCompact
        font.pixelSize: ui.caption
        color: ui.textMuted
        text: (playlist.count === 1 ? qsTr("1 item") : qsTr("%Ln items", "", playlist.count ?? 0)) + qsTr(" · %1").arg(ui.time(playlist.totalDuration ?? 0))
    }
    Item {
        id: footer
        anchors.bottom: parent.bottom
        width: parent.width
        height: ui.s8
        Rectangle { width: parent.width; height: 1; color: ui.hairline }
        Row {
            anchors.left: parent.left
            anchors.leftMargin: ui.s4
            anchors.verticalCenter: parent.verticalCenter
            spacing: ui.s2
            PanelIconButton { icon: "plus"; tip: qsTr("Add files"); onClicked: actions.run("open-file") }
            PanelIconButton { icon: "folder-open"; tip: qsTr("Add folder"); onClicked: actions.run("open-folder") }
            PanelIconButton {
                icon: "shuffle"
                active: !!playlist.shuffle
                tip: qsTr("Shuffle")
                onClicked: actions.run("shuffle")
            }
            PanelIconButton {
                icon: playlist.repeat === "one" ? "repeat-1" : "repeat"
                active: !!playlist.repeat && playlist.repeat !== "off"
                tip: playlist.repeat === "one" ? qsTr("Repeat one") : active ? qsTr("Repeat all") : qsTr("Repeat off")
                onClicked: actions.run("repeat")
            }
            PanelIconButton {
                icon: "arrow-up-down"
                tip: qsTr("Sort playlist")
                enabled: playlist.count > 1
                onClicked: sort.open()
                T.Popup {
                    id: sort
                    width: 180
                    height: order.implicitHeight + padding * 2
                    y: -height - ui.s2
                    margins: ui.s3
                    padding: ui.s3
                    focus: true
                    background: Rectangle { color: ui.surfaceRaised; border.color: ui.border; radius: ui.radius }
                    contentItem: Column {
                        id: order
                        spacing: ui.s1
                        Repeater {
                            model: [[qsTr("Name"), "name"], [qsTr("Date"), "date"], [qsTr("Random"), "random"]]
                            PanelRow {
                                required property var modelData
                                text: modelData[0]
                                onClicked: {
                                    if (typeof playlist.sortBy === "function") playlist.sortBy(modelData[1])
                                    sort.close()
                                }
                            }
                        }
                    }
                }
            }
        }
        Row {
            anchors.right: parent.right
            anchors.rightMargin: ui.s4
            anchors.verticalCenter: parent.verticalCenter
            enabled: playlist.count > 0
            PanelIconButton { icon: "save"; tip: qsTr("Save playlist…"); onClicked: actions.run("save-playlist") }
            PanelIconButton {
                icon: "trash-2"
                tip: qsTr("Clear playlist")
                onClicked: if (typeof playlist.clear === "function") playlist.clear()
            }
        }
    }
}
