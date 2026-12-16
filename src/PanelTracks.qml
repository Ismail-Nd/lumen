import QtQuick

PanelBody {
    id: tracks
    property var marks: []
    property int editing: -1
    property real markTime: 0
    property var favorites: typeof settings.value === "function" ? settings.value("favorites", []) : []

    function refresh() {
        editing = -1
        editor.visible = false
        marks = player.path && typeof history.bookmarks === "function" ? history.bookmarks(player.path) : []
    }
    function begin(index) {
        editing = index
        markTime = index < 0 ? player.position : marks[index].time
        editor.text = index < 0 ? qsTr("Bookmark %1").arg(ui.time(markTime)) : marks[index].title
        editor.visible = true
        editor.edit()
    }
    function saveMark(name) {
        if (!player.path || typeof history.addBookmark !== "function")
            return
        const time = markTime
        if (editing >= 0 && typeof history.removeBookmark === "function")
            history.removeBookmark(player.path, editing)
        history.addBookmark(player.path, time, name || ui.time(time))
        refresh()
    }
    function pin(path, title) {
        if (!path) return
        const next = favorites.filter(f => f.path !== path)
        if (next.length === favorites.length)
            next.push({path, title})
        favorites = next
        if (typeof settings.setValue === "function")
            settings.setValue("favorites", next)
    }

    Component.onCompleted: refresh()
    Connections { target: player; function onPathChanged() { tracks.refresh() } }
    Connections {
        target: history
        ignoreUnknownSignals: true
        function onBookmarksChanged() { tracks.refresh() }
    }

    PanelSection { text: qsTr("Chapters") }
    PanelText {
        visible: !player.chapters.length
        height: ui.row
        leftPadding: tracks.inset
        text: qsTr("No chapters")
        color: ui.textMuted
    }
    Repeater {
        model: player.chapters
        PanelRow {
            required property int index
            required property var modelData
            text: modelData.title || qsTr("Chapter %1").arg(index + 1)
            trailing: ui.time(modelData.time)
            selected: player.chapter === index
            onClicked: player.setChapter(index)
        }
    }

    PanelSection { text: qsTr("Bookmarks") }
    Repeater {
        model: tracks.marks
        PanelRow {
            id: mark
            required property int index
            required property var modelData
            text: modelData.title || qsTr("Bookmark %1").arg(index + 1)
            trailing: ui.time(modelData.time)
            reserve: tools.width
            onClicked: player.seek(modelData.time)
            Row {
                id: tools
                anchors.right: parent.right
                anchors.rightMargin: ui.s3
                anchors.verticalCenter: parent.verticalCenter
                PanelIconButton {
                    icon: "pencil"
                    width: 20
                    height: 20
                    iconSize: ui.s5
                    tip: qsTr("Rename bookmark")
                    onClicked: tracks.begin(mark.index)
                }
                PanelIconButton {
                    icon: "x"
                    width: 20
                    height: 20
                    iconSize: ui.s5
                    tip: qsTr("Remove bookmark")
                    onClicked: history.removeBookmark(player.path, mark.index)
                }
            }
        }
    }
    PanelField {
        id: editor
        visible: false
        hint: qsTr("Bookmark name")
        onSubmitted: value => tracks.saveMark(value)
    }
    Row {
        x: ui.s6 - ui.s3
        spacing: ui.s3
        topPadding: ui.s3
        PanelButton {
            enabled: !!player.path
            text: editor.visible ? qsTr("Save bookmark") : qsTr("Add bookmark")
            onClicked: editor.visible ? tracks.saveMark(editor.text.trim()) : tracks.begin(-1)
        }
        PanelButton { visible: editor.visible; text: qsTr("Cancel"); onClicked: tracks.refresh() }
    }

    PanelSection { text: qsTr("Video tracks") }
    PanelTrackList { kind: "video" }

    PanelSection { text: qsTr("Favorites") }
    Repeater {
        model: tracks.favorites
        PanelRow {
            id: favorite
            required property var modelData
            text: modelData.title
            detail: modelData.path
            reserve: ui.s7
            onClicked: win.openFiles([modelData.path], false)
            PanelIconButton {
                anchors.right: parent.right
                anchors.rightMargin: ui.s3
                anchors.verticalCenter: parent.verticalCenter
                icon: "pin-off"
                tip: qsTr("Unpin")
                iconSize: ui.s5
                onClicked: tracks.pin(favorite.modelData.path, "")
            }
        }
    }
    Row {
        x: ui.s6 - ui.s3
        spacing: ui.s3
        topPadding: ui.s3
        PanelButton {
            text: qsTr("Pin current")
            enabled: !!player.path && !tracks.favorites.some(f => f.path === player.path)
            onClicked: tracks.pin(player.path, player.title || player.path)
        }
        PanelButton {
            text: qsTr("Pin path or URL…")
            onClicked: { pathField.visible = true; pathField.edit() }
        }
    }
    PanelField {
        id: pathField
        visible: false
        hint: qsTr("File, folder or URL")
        onSubmitted: value => {
            if (value && !tracks.favorites.some(f => f.path === value))
                tracks.pin(value, value)
            visible = false
            text = ""
        }
    }
}
